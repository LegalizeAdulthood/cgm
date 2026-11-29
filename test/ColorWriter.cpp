#include "WriterFixture.h"

#include <catch2/catch.hpp>
#include <sstream>

using namespace std::string_literals;

TEST_CASE("Colour writers encode full-width RGB and indexed attributes", "[color]")
{
    const bool binary = GENERATE(false, true);
    const bool direct = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    if (binary)
    {
        writer->colorPrecisionBinary(32);
        writer->colorIndexPrecisionBinary(32);
    }
    else
    {
        writer->colorPrecisionClearText(UINT32_MAX);
        writer->colorIndexPrecisionClearText(UINT32_MAX);
    }
    writer->colorSelectionMode(direct ? cgm::ColorMode::Direct : cgm::ColorMode::Indexed);
    const cgm::ColorValue value = direct ? cgm::ColorValue{cgm::DirectColor{0x80000000, 2, UINT32_MAX}}
                                         : cgm::ColorValue{cgm::ColorIndex{UINT32_MAX}};
    const std::string before = stream.str();

    writer->lineColor(value);
    writer->markerColor(value);
    writer->textColor(value);
    writer->fillColor(value);

    const std::string expected = binary
        ? (direct ? "\x50\x8c\x80\x00\x00\x00\x00\x00\x00\x02\xff\xff\xff\xff"
                    "\x51\x0c\x80\x00\x00\x00\x00\x00\x00\x02\xff\xff\xff\xff"
                    "\x51\xcc\x80\x00\x00\x00\x00\x00\x00\x02\xff\xff\xff\xff"
                    "\x52\xec\x80\x00\x00\x00\x00\x00\x00\x02\xff\xff\xff\xff"s
                  : "\x50\x84\xff\xff\xff\xff\x51\x04\xff\xff\xff\xff\x51\xc4\xff\xff\xff\xff"
                    "\x52\xe4\xff\xff\xff\xff"s)
        : (direct ? "LineColr 2147483648 2 4294967295;\nMarkerColr 2147483648 2 4294967295;\n"
                    "TextColr 2147483648 2 4294967295;\nFillColr 2147483648 2 4294967295;\n"s
                  : "LineColr 4294967295;\nMarkerColr 4294967295;\nTextColr 4294967295;\nFillColr 4294967295;\n"s);
    CHECK(stream.str() == before + expected);
}

TEST_CASE("Background colour remains direct in indexed mode", "[color]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);

    writer->backgroundColor(cgm::DirectColor{17, 48, 63});

    CHECK(stream.str() == (binary ? "\x20\xe3\x11\x30\x3f\x00"s : "BackColr 17 48 63;\n"s));
}

TEST_CASE("Colour arguments must match the writer's active selection mode", "[color]")
{
    const bool direct = GENERATE(false, true);
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    writer->colorSelectionMode(direct ? cgm::ColorMode::Direct : cgm::ColorMode::Indexed);
    const std::string before = stream.str();

    if (direct)
        CHECK_THROWS_AS(writer->lineColor(1), std::invalid_argument);
    else
        CHECK_THROWS_AS(writer->lineColor(cgm::DirectColor{1, 2, 3}), std::invalid_argument);

    CHECK(stream.str() == before);
}

// Colour writer tests
