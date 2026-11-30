#include "WriterFixture.h"

#include <catch2/catch.hpp>

using namespace std::string_literals;

TEST_CASE("Identified external records preserve the supplied byte length", "[records]")
{
    const bool binary = GENERATE(false, true);
    const bool escape = GENERATE(false, true);
    const bool empty = GENERATE(false, true);
    const std::string source = "A\0\"suffix"s;
    const std::string_view record(source.data(), empty ? 0 : 3);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);

    if (escape)
        writer->escape(-7, record);
    else
        writer->applicationData(-7, record);

    if (binary)
    {
        const std::string header = std::string(1, escape ? '\x60' : '\x70')
            + static_cast<char>((escape ? 0x20 : 0x40) + (empty ? 3 : 6));
        CHECK(output.str() == header + "\xff\xf9"s + (empty ? "\x00\x00"s : "\x03" "A\0\""s));
    }
    else
        CHECK(output.str() == (escape ? "Escape -7 "s : "ApplData -7 "s)
            + (empty ? "\"\";\n"s : "\"A\0\"\"\";\n"s));
}

TEST_CASE("Messages encode their action flag before the text", "[records]")
{
    const bool binary = GENERATE(false, true);
    const bool action = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);

    writer->message(action ? cgm::MessageAction::Action : cgm::MessageAction::NoAction, "go");

    if (binary)
        CHECK(output.str() == "\x70\x25\x00"s + static_cast<char>(action) + "\x02go\x00"s);
    else
        CHECK(output.str() == (action ? "Message Action \"go\";\n" : "Message NoAction \"go\";\n"));
}

TEST_CASE("GDP writes its points before the opaque record", "[records]")
{
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    if (real)
        writer->vdcType(cgm::VdcType::Real);
    if (binary)
        writer->intPrecisionBinary(24);
    output.str("");
    const std::string bytes = "x\0y"s;

    if (real)
        writer->generalizedDrawingPrimitiveReal(-7, {{0.25, 0.5}}, bytes);
    else
        writer->generalizedDrawingPrimitive(-7, {{1, -2}, {3, 4}}, bytes);

    if (binary)
    {
        CHECK(output.str() == (real
            ? "\x41\x52\xff\xff\xf9\x00\x00\x01\x00\x00\x40\x00\x00\x00\x80\x00\x03" "x\0y"s
            : "\x41\x52\xff\xff\xf9\x00\x00\x02\x00\x01\xff\xfe\x00\x03\x00\x04\x03" "x\0y"s));
    }
    else
        CHECK(output.str() == (real ? "GDP -7 0.25,0.5 \"x\0y\";\n"s : "GDP -7 1,-2 3,4 \"x\0y\";\n"s));
}

TEST_CASE("GDP accepts an empty point list and record", "[records]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);

    writer->generalizedDrawingPrimitive(-1, {}, "");

    CHECK(output.str() == (binary ? "\x41\x45\xff\xff\x00\x00\x00\x00"s : "GDP -1 \"\";\n"s));
}

TEST_CASE("Binary GDP rejects a point count outside the general integer precision", "[records]")
{
    WriterFixture<cgm::Encoding::Binary> fixture;
    fixture.writer->intPrecisionBinary(8);
    fixture.stream.str("");
    const std::vector<cgm::Point<int>> points(128, {2, 3});

    CHECK_THROWS_AS(fixture.writer->generalizedDrawingPrimitive(-1, points, ""), std::out_of_range);

    CHECK(fixture.stream.str().empty());
}
