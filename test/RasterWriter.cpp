#include "WriterFixture.h"

#include <catch2/catch.hpp>
#include <sstream>

using namespace std::string_literals;

using RasterBinaryWriter = WriterFixture<cgm::Encoding::Binary>;

TEST_CASE_METHOD(RasterBinaryWriter, "Counted cell arrays pack indexed rows with a distinct final row", "[raster]")
{
    const cgm::ColorGrid grid{3, 2, 2, {cgm::ColorIndex{1}, cgm::ColorIndex{2}, cgm::ColorIndex{3},
        cgm::ColorIndex{3}, cgm::ColorIndex{2}, cgm::ColorIndex{1}}};

    writer->cellArray({0, 0}, {3, 2}, {3, 0}, grid);
    writer->lineType(1);

    CHECK(stream.str() ==
        "\x41\x37\x00\x00\x00\x00\x00\x03\x00\x02\x00\x03\x00\x00\x00\x03\x00\x02\x00\x02\x00\x01"
        "\x6c\x00\xe4\x00\x50\x42\x00\x01"s);
}

TEST_CASE_METHOD(RasterBinaryWriter, "Packed direct cells use the local width for each RGB component", "[raster]")
{
    writer->colorSelectionMode(cgm::ColorMode::Direct);
    const std::string prefix = stream.str();
    const cgm::ColorGrid grid{2, 1, 1, {cgm::DirectColor{1, 0, 0}, cgm::DirectColor{0, 1, 1}}};

    writer->cellArray({0, 0}, {2, 1}, {2, 0}, grid);

    CHECK(stream.str() == prefix +
        "\x41\x35\x00\x00\x00\x00\x00\x02\x00\x01\x00\x02\x00\x00\x00\x02\x00\x01\x00\x01\x00\x01\x8c\x00"s);
}

TEST_CASE_METHOD(RasterBinaryWriter, "Counted cell arrays reject bad dimensions or lengths before writing", "[raster]")
{
    const auto dimensions = GENERATE(table<int, int>({{0, 1}, {1, -1}, {2, 1}}));
    const cgm::ColorGrid grid{std::get<0>(dimensions), std::get<1>(dimensions), 0, {cgm::ColorIndex{1}}};

    CHECK_THROWS_AS(writer->cellArray({0, 0}, {2, 1}, {2, 0}, grid), std::invalid_argument);

    CHECK(stream.str().empty());
}

TEST_CASE_METHOD(RasterBinaryWriter, "Binary cell runs keep cell counts adjacent to sub-octet colours", "[raster]")
{
    const cgm::ColorRunGrid grid{3, 2, 2, {
        {{1, cgm::ColorIndex{1}}, {2, cgm::ColorIndex{2}}}, {{3, cgm::ColorIndex{3}}}}};

    writer->cellArrayRuns({0, 0}, {3, 2}, {3, 0}, grid);

    CHECK(stream.str() ==
        "\x41\x3d\x00\x00\x00\x00\x00\x03\x00\x02\x00\x03\x00\x00\x00\x03\x00\x02\x00\x02\x00\x00"
        "\x00\x01\x40\x00\xa0\x00\x00\x03\xc0\x00"s);
}

TEST_CASE_METHOD(RasterBinaryWriter, "Binary cell runs reject invalid counts without writing", "[raster]")
{
    const int count = GENERATE(-1, 0, 1, 3);
    const cgm::ColorRunGrid grid{2, 1, 0, {{{count, cgm::ColorIndex{1}}}}};

    CHECK_THROWS_AS(writer->cellArrayRuns({0, 0}, {2, 1}, {2, 0}, grid), std::invalid_argument);

    CHECK(stream.str().empty());
}

using RasterClearWriter = WriterFixture<cgm::Encoding::ClearText>;

TEST_CASE_METHOD(RasterClearWriter, "Clear-text cell arrays write flat RGB cells at their local limit", "[raster]")
{
    writer->colorSelectionMode(cgm::ColorMode::Direct);
    const std::string prefix = stream.str();
    const cgm::ColorGrid grid{2, 1, 300, {cgm::DirectColor{300, 20, 1}, cgm::DirectColor{1, 20, 300}}};

    writer->cellArray({0, 0}, {2, 1}, {2, 0}, grid);

    CHECK(stream.str() == prefix + "CellArray 0,0 2,1 2,0 2 1 300\n 300 20 1, 1 20 300;\n");
}

TEST_CASE_METHOD(RasterClearWriter, "Clear-text cell arrays write grouped rows with repeated end cells", "[raster]")
{
    const cgm::ColorRowGrid grid{3, 2, 7, {
        {cgm::ColorIndex{1}, cgm::ColorIndex{2}}, {cgm::ColorIndex{3}}}};

    writer->cellArrayRows({0, 0}, {3, 2}, {3, 0}, grid);

    CHECK(stream.str() == "CellArray 0,0 3,2 3,0 3 2 7\n ( 1, 2)\n ( 3);\n");
}

TEST_CASE_METHOD(RasterClearWriter, "Clear-text cell arrays reject invalid grouped rows before writing", "[raster]")
{
    const std::vector<cgm::ColorValue> row = GENERATE(
        std::vector<cgm::ColorValue>{}, (std::vector<cgm::ColorValue>{cgm::ColorIndex{1}, cgm::ColorIndex{2}}));
    const cgm::ColorRowGrid grid{1, 1, 7, {row}};

    CHECK_THROWS_AS(writer->cellArrayRows({0, 0}, {1, 1}, {1, 0}, grid), std::invalid_argument);

    CHECK(stream.str().empty());
}

TEST_CASE_METHOD(RasterBinaryWriter, "Binary real cell arrays keep P Q R before the integer dimensions", "[raster]")
{
    writer->vdcType(cgm::VdcType::Real);
    const std::string prefix = stream.str();
    const cgm::ColorGrid grid{1, 1, 2, {cgm::ColorIndex{1}}};

    writer->cellArrayReal({0.25, 0.5}, {0.75, 1.0}, {0.75, 0.5}, grid);

    CHECK(stream.str() == prefix +
        "\x41\x3f\x00\x21\x00\x00\x40\x00\x00\x00\x80\x00\x00\x00\xc0\x00"
        "\x00\x01\x00\x00\x00\x00\xc0\x00\x00\x00\x80\x00"
        "\x00\x01\x00\x01\x00\x02\x00\x01\x40\x00"s);
}

TEST_CASE_METHOD(RasterClearWriter, "Clear-text real cell arrays write real origins with grouped rows", "[raster]")
{
    writer->vdcType(cgm::VdcType::Real);
    const std::string prefix = stream.str();
    const cgm::ColorRowGrid grid{1, 1, 7, {{cgm::ColorIndex{1}}}};

    writer->cellArrayRowsReal({0.25, 0.5}, {0.75, 1.0}, {0.75, 0.5}, grid);

    CHECK(stream.str() == prefix + "CellArray 0.25,0.5 0.75,1 0.75,0.5 1 1 7\n ( 1);\n");
}

TEST_CASE_METHOD(RasterBinaryWriter, "Binary pattern tables pack colours across row boundaries", "[raster]")
{
    const cgm::ColorGrid grid{3, 2, 2, {cgm::ColorIndex{1}, cgm::ColorIndex{2}, cgm::ColorIndex{3},
        cgm::ColorIndex{3}, cgm::ColorIndex{2}, cgm::ColorIndex{1}}};

    writer->patternTable(5, grid);

    CHECK(stream.str() == "\x54\x0a\x00\x05\x00\x03\x00\x02\x00\x02\x6f\x90"s);
}

TEST_CASE_METHOD(RasterClearWriter, "Clear-text pattern tables write direct entries at the local limit", "[raster]")
{
    writer->colorSelectionMode(cgm::ColorMode::Direct);
    const std::string prefix = stream.str();
    const cgm::ColorGrid grid{2, 1, 300, {cgm::DirectColor{300, 20, 1}, cgm::DirectColor{1, 20, 300}}};

    writer->patternTable(5, grid);

    CHECK(stream.str() == prefix + "PatTable 5 2 1 300\n 300 20 1, 1 20 300;\n");
}

TEST_CASE("Pattern tables reject mismatched cell counts before writing", "[raster]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    const cgm::ColorGrid grid{1, 2, 0, {cgm::ColorIndex{1}}};

    CHECK_THROWS_AS(writer->patternTable(5, grid), std::invalid_argument);

    CHECK(output.str().empty());
}
