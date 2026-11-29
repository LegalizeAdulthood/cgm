#include "ReaderFixture.h"

#include <sstream>

using namespace std::string_literals;
using cgm_test::readElements;
using cgm_test::readFailure;

TEST_CASE("Nested defaults are returned together and restored before every picture", "[reader][defaults]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    // Like Starlink GK2NOP, apply the stored replacement when starting each picture.
    const std::string input = binary
        ? cgm_test::binaryBegin + "\x10\x22\x00\x02\x11\x62\x00\x00"
          "\x11\x88\x20\x62\x00\x00\x30\xc2\x00\x00"
          "\x00\x62\x01p\x00\x80\x50\x62\x00\x09\x20\x62\x00\x01\x50\x64\x00\x00\x80\x00"
          "\x00\xa0\x00\x62\x01q\x00\x80\x50\x62\x00\x07"s
        : cgm_test::clearBegin + "MFVERSION 2; MFELEMLIST ''; BEGMFDEFAULTS; LINEWIDTHMODE ABS; CLIP OFF;"
          "ENDMFDEFAULTS; BEGPIC 'p'; BEGPICBODY; LINEWIDTH 9; LINEWIDTHMODE SCALED; LINEWIDTH .5;"
          "ENDPIC; BEGPIC 'q'; BEGPICBODY; LINEWIDTH 7;";
    std::istringstream stream(input);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 3);

    const cgm::Element scope = reader->next().value();
    readElements(*reader, 1);
    const cgm::Element firstBody = reader->next().value();
    const cgm::Element firstWidth = reader->next().value();
    readElements(*reader, 2);
    readElements(*reader, 2);
    const cgm::Element secondBody = reader->next().value();
    const cgm::Element secondWidth = reader->next().value();

    const std::vector<cgm::Element> &nested = std::get<cgm::MetafileDefaultsReplacement>(scope).payload->elements;
    REQUIRE(nested.size() == 2);
    CHECK(std::get<cgm::SizeSpecification>(nested[0]).mode == cgm::SpecificationMode::Absolute);
    CHECK_FALSE(std::get<cgm::ClipIndicator>(nested[1]).enabled);
    CHECK_FALSE(std::get<cgm::BeginPictureBody>(firstBody).clippingEnabled);
    CHECK_FALSE(std::get<cgm::BeginPictureBody>(secondBody).clippingEnabled);
    CHECK(std::get<std::int64_t>(std::get<cgm::AttributeSize>(firstWidth).value) == 9);
    CHECK(std::get<std::int64_t>(std::get<cgm::AttributeSize>(secondWidth).value) == 7);
}

TEST_CASE("Defaults readers reject illegal or truncated nested elements", "[reader][defaults]")
{
    const auto fixture = GENERATE(table<cgm::Encoding, cgm::ReadErrorKind, std::string>({
        {cgm::Encoding::Binary, cgm::ReadErrorKind::Malformed, "\x11\x82\x40\x20"s},
        {cgm::Encoding::Binary, cgm::ReadErrorKind::Truncated, "\x11\x84\x50\x64\x00\x00"s},
        {cgm::Encoding::ClearText, cgm::ReadErrorKind::Malformed, "BEGMFDEFAULTS; LINE 0,0 1,1; ENDMFDEFAULTS;"},
        {cgm::Encoding::ClearText, cgm::ReadErrorKind::Truncated, "BEGMFDEFAULTS; LINEWIDTH 0.5;"}
    }));
    const cgm::Encoding encoding = std::get<0>(fixture);
    const bool binary = encoding == cgm::Encoding::Binary;
    std::istringstream stream((binary ? cgm_test::binaryMinimalDescriptor() : cgm_test::clearMinimalDescriptor())
        + std::get<2>(fixture) + (binary ? cgm_test::binaryEnd : ""s));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 3);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == std::get<1>(fixture));
    if (binary)
        CHECK(stream.tellg() == static_cast<std::streamoff>(cgm_test::binaryMinimalDescriptor().size()
            + std::get<2>(fixture).size()));
}

TEST_CASE("Scoped defaults round trip and supply the next picture's precision", "[reader][defaults]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    std::ostringstream bytes;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(bytes, encoding);
    writer->beginMetafile("defaults");
    writer->metafileVersion(1);
    writer->metafileElementList({{1, 12}, {2, 3}, {3, 1}, {5, 3}});
    writer->metafileDefaultsReplacement([binary](cgm::MetafileWriter &defaults) {
        if (binary)
            defaults.vdcIntegerPrecisionBinary(24);
        else
            defaults.vdcIntegerPrecisionClearText(-100000, 100000);
        defaults.lineWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    });
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->lineWidth(65536);
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(bytes.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 6);

    const cgm::Element size = reader->next().value();

    CHECK(std::get<std::int64_t>(std::get<cgm::AttributeSize>(size).value) == 65536);
    readElements(*reader, 2);
    CHECK_FALSE(reader->next());
}
