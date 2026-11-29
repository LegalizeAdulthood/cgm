#include "WriterFixture.h"

#include <catch2/catch.hpp>
#include <sstream>
#include <string>

using namespace std::string_literals;

TEST_CASE("Writers encode edge widths with their selected specification modes", "[sizes]")
{
    const bool binary = GENERATE(false, true);
    const auto mode = GENERATE(table<cgm::SpecificationMode, int, float, std::string>({
        {cgm::SpecificationMode::Absolute, 0, 8.0f, "EdgeWidthMode Abs;\nEdgeWidth 8;\n"},
        {cgm::SpecificationMode::Scaled, 1, 0.5f, "EdgeWidthMode Scaled;\nEdgeWidth 0.5;\n"},
        {cgm::SpecificationMode::Fractional, 2, 0.5f, "EdgeWidthMode Fractional;\nEdgeWidth 0.5;\n"},
        {cgm::SpecificationMode::Millimetres, 3, 0.5f, "EdgeWidthMode MM;\nEdgeWidth 0.5;\n"}
    }));
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->metafileVersion(3);
    const std::string before = stream.str();

    writer->edgeWidthSpecificationMode(std::get<0>(mode));
    writer->edgeWidth(std::get<2>(mode));

    const std::string expected = binary ? "\x20\xa2\x00"s + static_cast<char>(std::get<1>(mode))
        + (std::get<1>(mode) == 0 ? "\x53\x82\x00\x08"s : "\x53\x84\x00\x00\x80\x00"s) : std::get<3>(mode);
    CHECK(stream.str() == before + expected);
}

TEST_CASE("Writers require version three for fractional and millimetre modes", "[sizes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const cgm::SpecificationMode mode = GENERATE(cgm::SpecificationMode::Fractional, cgm::SpecificationMode::Millimetres);
    const int version = GENERATE(1, 2);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    writer->metafileVersion(version);
    const std::string before = stream.str();

    CHECK_THROWS_AS(writer->lineWidthSpecificationMode(mode), std::invalid_argument);
    CHECK_THROWS_AS(writer->markerSizeSpecificationMode(mode), std::invalid_argument);
    CHECK_THROWS_AS(writer->edgeWidthSpecificationMode(mode), std::invalid_argument);

    CHECK(stream.str() == before);
}

TEST_CASE("Binary absolute real widths use the active VDC format", "[sizes]")
{
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, cgm::Encoding::Binary);
    writer->vdcType(cgm::VdcType::Real);
    writer->realPrecisionBinary(cgm::RealPrecision::Floating, 12, 52);
    writer->edgeWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    const std::string before = stream.str();

    writer->edgeWidth(cgm::FixedPointReal{0, 0x80000000});

    CHECK(stream.str() == before + "\x53\x84\x00\x00\x80\x00"s);
}

TEST_CASE("Edge widths return to scaled mode at the next picture", "[sizes]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->beginPicture("first");
    writer->edgeWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    writer->endPicture();
    writer->beginPicture("second");
    const std::string before = stream.str();

    writer->edgeWidth(0.5f);

    CHECK(stream.str() == before + (binary ? "\x53\x84\x00\x00\x80\x00"s : "EdgeWidth 0.5;\n"s));
}

TEST_CASE("Binary NO-OP writes raw padding and preserves the next command boundary", "[binary][no-op]")
{
    const auto fixture = GENERATE(table<std::string, std::string>({
        {""s, "\x00\x00"s},
        {"\xff\x00\x7f"s, "\x00\x03\xff\x00\x7f\x00"s},
        {std::string(31, 'x'), "\x00\x1f\x00\x1f"s + std::string(31, 'x') + '\0'},
        {std::string(10240, 'a') + 'b', "\x00\x1f\xa8\x00"s + std::string(10240, 'a') + "\x00\x01" "b\0"s}
    }));
    const std::string &bytes = std::get<0>(fixture);
    const std::vector<std::uint8_t> payload(bytes.begin(), bytes.end());
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, cgm::Encoding::Binary);

    writer->noOp(payload);
    writer->beginMetafile("n");

    CHECK(stream.str() == std::get<1>(fixture) + "\x00\x22\x01n"s);
}

TEST_CASE("The clear-text writer rejects binary NO-OP padding", "[clear-text][no-op]")
{
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, cgm::Encoding::ClearText);

    CHECK_THROWS_AS(writer->noOp({1, 2}), std::logic_error);

    CHECK(stream.str().empty());
}
