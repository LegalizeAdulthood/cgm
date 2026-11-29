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

// Picture reader tests
