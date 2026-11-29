#include "ReaderFixture.h"

#include <sstream>

using namespace std::string_literals;
using cgm_test::binaryBegin;
using cgm_test::clearBegin;
using cgm_test::readElements;
using cgm_test::readFailure;

namespace
{

const std::string binaryDescriptor = binaryBegin + "\x10\x22\x00\x01\x11\x62\x00\x00"s;
const std::string binaryPicture = "\x00\x62\x01p"s;
const std::string binaryBody = "\x00\x80"s;
const std::string clearDescriptor = clearBegin + "MFVERSION 1; MFELEMLIST '';";
const std::string clearPicture = "BEGPIC 'p';";
const std::string clearBody = "BEGPICBODY;";

}

TEST_CASE("The reader retains the factor in either scaling mode", "[reader][scaling]")
{
    const bool metric = GENERATE(false, true);
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string command = binary
        ? "\x20\x26\x00"s + static_cast<char>(metric) + "\x40\x20\x00\x00"s
        : (metric ? "SCALEMODE METRIC 2.5;"s : "SCALEMODE ABSTRACT 2.5;"s);
    std::istringstream stream((binary ? binaryDescriptor + binaryPicture : clearDescriptor + clearPicture)
        + command);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 4);

    const cgm::Element element = reader->next().value();

    const cgm::PictureScaling &scaling = std::get<cgm::PictureScaling>(element);
    CHECK(scaling.mode == (metric ? cgm::ScalingMode::Metric : cgm::ScalingMode::Abstract));
    CHECK(scaling.factor == 2.5);
}

TEST_CASE("Binary scaling uses the most recent floating precision", "[reader][scaling]")
{
    std::istringstream stream(binaryDescriptor + "\x10\xa6\x00\x00\x00\x0c\x00\x34"
        "\x10\xa6\x00\x01\x00\x10\x00\x10"s + binaryPicture
        + "\x20\x2a\x00\x01\x3f\xf0\x00\x00\x00\x00\x00\x01"s);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 6);

    const cgm::Element element = reader->next().value();

    CHECK(std::get<cgm::PictureScaling>(element).factor == 1.0000000000000002);
}

TEST_CASE("Scaling rejects missing factors and invalid enumerations", "[reader][scaling]")
{
    const auto fixture = GENERATE(table<cgm::Encoding, std::string>({
        {cgm::Encoding::Binary, "\x20\x22\x00\x00"s},
        {cgm::Encoding::Binary, "\x20\x26\x00\x02\x40\x20\x00\x00"s},
        {cgm::Encoding::ClearText, "SCALEMODE ABSTRACT;"},
        {cgm::Encoding::ClearText, "SCALEMODE INVALID 1;"}
    }));
    const cgm::Encoding encoding = std::get<0>(fixture);
    std::istringstream stream((encoding == cgm::Encoding::Binary ? binaryDescriptor + binaryPicture
                                                                 : clearDescriptor + clearPicture)
        + std::get<1>(fixture));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 4);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}


TEST_CASE("Size readers apply the mode to each attribute's operand", "[reader][sizes]")
{
    const bool binary = GENERATE(false, true);
    const auto fixture = GENERATE(table<cgm::SizeAttribute, cgm::SpecificationMode, int, int, std::string>({
        {cgm::SizeAttribute::LineWidth, cgm::SpecificationMode::Absolute, 3, 3, "LINEWIDTHMODE ABS; LINEWIDTH 3;"},
        {cgm::SizeAttribute::MarkerSize, cgm::SpecificationMode::Scaled, 4, 7, "MARKERSIZEMODE SCALED; MARKERSIZE 0.5;"},
        {cgm::SizeAttribute::EdgeWidth, cgm::SpecificationMode::Fractional, 5, 28, "EDGEWIDTHMODE FRACTIONAL; EDGEWIDTH 0.5;"},
        {cgm::SizeAttribute::EdgeWidth, cgm::SpecificationMode::Millimetres, 5, 28, "EDGEWIDTHMODE MM; EDGEWIDTH 0.5;"}
    }));
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const cgm::SpecificationMode mode = std::get<1>(fixture);
    const bool absolute = mode == cgm::SpecificationMode::Absolute;
    const std::string prefix = binary ? binaryBegin + "\x10\x22\x00\x03\x11\x62\x00\x00"s + binaryPicture + binaryBody
                                     : clearBegin + "MFVERSION 3; MFELEMLIST ''; " + clearPicture + clearBody;
    const std::string binaryMode = "\x20"s + static_cast<char>(std::get<2>(fixture) * 32 + 2)
        + '\0' + static_cast<char>(mode);
    const std::string binarySize = std::string(1, static_cast<char>(0x50 | (std::get<3>(fixture) >> 3)))
        + static_cast<char>(std::get<3>(fixture) * 32 + (absolute ? 2 : 4))
        + (absolute ? "\x00\x03"s : "\x00\x00\x80\x00"s);
    std::istringstream stream(prefix + (binary ? binaryMode + binarySize : std::get<4>(fixture)));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::Element specification = reader->next().value();
    const cgm::Element element = reader->next().value();

    CHECK(std::get<cgm::SizeSpecification>(specification).attribute == std::get<0>(fixture));
    CHECK(std::get<cgm::SizeSpecification>(specification).mode == mode);
    const cgm::AttributeSize &size = std::get<cgm::AttributeSize>(element);
    CHECK(size.attribute == std::get<0>(fixture));
    CHECK(size.mode == mode);
    if (absolute)
        CHECK(std::get<std::int64_t>(size.value) == 3);
    else if (binary)
        CHECK(std::get<cgm::FixedPointReal>(size.value).fraction == 0x80000000);
    else
        CHECK(std::get<double>(size.value) == 0.5);
}

TEST_CASE("Reader size modes respect metafile version and picture placement", "[reader][sizes]")
{
    const auto fixture = GENERATE(table<int, bool, std::string>({
        {1, true, "EDGEWIDTHMODE ABS;"}, {2, false, "MARKERSIZEMODE MM;"},
        {2, true, "LINEWIDTHMODE FRACTIONAL;"}
    }));
    const bool inBody = std::get<1>(fixture);
    std::istringstream stream(clearBegin + "MFVERSION " + std::to_string(std::get<0>(fixture))
        + "; MFELEMLIST '';" + clearPicture + (inBody ? clearBody : ""s) + std::get<2>(fixture));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    readElements(*reader, inBody ? 5 : 4);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Absolute real sizes and the next picture's default sizes round trip", "[reader][sizes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream bytes;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(bytes, encoding);
    writer->beginMetafile("sizes");
    writer->metafileVersion(2);
    writer->metafileElementList({{1, 3}, {2, 5}, {5, 28}});
    writer->vdcType(cgm::VdcType::Real);
    writer->beginPicture("first");
    writer->beginPictureBody();
    writer->edgeWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    writer->edgeWidth(0.5f);
    writer->endPicture();
    writer->beginPicture("second");
    writer->beginPictureBody();
    writer->edgeWidth(0.25f);
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(bytes.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 7);

    const cgm::Element first = reader->next().value();
    readElements(*reader, 3);
    const cgm::Element second = reader->next().value();

    CHECK(std::get<cgm::AttributeSize>(first).mode == cgm::SpecificationMode::Absolute);
    CHECK(std::get<cgm::AttributeSize>(second).mode == cgm::SpecificationMode::Scaled);
    if (encoding == cgm::Encoding::Binary)
    {
        CHECK(std::get<cgm::FixedPointReal>(std::get<cgm::AttributeSize>(first).value).fraction == 0x80000000);
        CHECK(std::get<cgm::FixedPointReal>(std::get<cgm::AttributeSize>(second).value).fraction == 0x40000000);
    }
    else
    {
        CHECK(std::get<double>(std::get<cgm::AttributeSize>(first).value) == 0.5);
        CHECK(std::get<double>(std::get<cgm::AttributeSize>(second).value) == 0.25);
    }
}

// Picture reader tests
