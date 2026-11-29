#include "ReaderFixture.h"
#include "WriterFixture.h"

#include <cmath>
#include <sstream>

using namespace cgm_test;

namespace
{
const std::string &binaryCellHeader()
{
    static const std::string header =
        "\x00\x00\x00\x00\x00\x03\x00\x02\x00\x03\x00\x00"
        "\x00\x03\x00\x02\x00\x00\x00\x01"s;
    return header;
}

std::unique_ptr<cgm::MetafileReader> rasterReader(std::istringstream &stream, std::string command,
    cgm::Encoding encoding = cgm::Encoding::Binary, std::string mode = {}, std::string vdc = {})
{
    const bool binary = encoding == cgm::Encoding::Binary;
    stream.str((binary ? binaryMinimalDescriptor() : clearMinimalDescriptor())
        + vdc + (binary ? "\x00\x62\x01p"s : "BEGPIC 'p';") + mode
        + (binary ? "\x00\x80"s : "BEGPICBODY;") + command);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5 + !mode.empty() + !vdc.empty());
    return reader;
}

void checkIndices(const cgm::ColorGrid &grid, const std::vector<unsigned int> &expected)
{
    REQUIRE(grid.cells.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i)
        CHECK(std::get<cgm::ColorIndex>(grid.cells[i]).value == expected[i]);
}

void checkDirectCells(const cgm::ColorGrid &grid, const std::vector<cgm::DirectColor> &expected)
{
    REQUIRE(grid.cells.size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const cgm::DirectColor actual = std::get<cgm::DirectColor>(grid.cells[i]);
        CHECK(actual.red == expected[i].red);
        CHECK(actual.green == expected[i].green);
        CHECK(actual.blue == expected[i].blue);
    }
}
}

TEST_CASE("Packed cell array accepts both final row lengths", "[raster]")
{
    const bool finalPaddingInPayload = GENERATE(false, true);
    // Ferret's mi_cellrow skips the alignment octet after three indices.
    const std::string command = (finalPaddingInPayload ? "\x41\x3c"s : "\x41\x3b"s)
        + binaryCellHeader() + "\x01\x02\x03\x00\x04\x05\x06\x00\x00\xa0"s;
    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader = rasterReader(stream, command);

    const cgm::CellArray array = std::get<cgm::CellArray>(*reader->next());

    CHECK(array.grid.columns == 3);
    CHECK(array.grid.rows == 2);
    CHECK(array.grid.localPrecision == 0);
    checkIndices(array.grid, {1, 2, 3, 4, 5, 6});
    CHECK(std::holds_alternative<cgm::EndPicture>(*reader->next()));
}

TEST_CASE_METHOD(WriterFixture<cgm::Encoding::Binary>, "Packed direct cells round trip at a sub-octet width", "[raster]")
{
    const cgm::ColorGrid grid{2, 1, 1, {cgm::DirectColor{1, 0, 0}, cgm::DirectColor{0, 1, 1}}};
    writer->colorSelectionMode(cgm::ColorMode::Direct);
    stream.str("");
    writer->cellArray({0, 0}, {2, 1}, {2, 0}, grid);
    std::istringstream input;
    std::unique_ptr<cgm::MetafileReader> reader =
        rasterReader(input, stream.str(), cgm::Encoding::Binary, "\x20\x42\x00\x01"s);

    const cgm::CellArray array = std::get<cgm::CellArray>(*reader->next());

    checkDirectCells(array.grid, {{1, 0, 0}, {0, 1, 1}});
}

TEST_CASE("Binary cell runs expand to the same index sequence as Starlink", "[raster]")
{
    // Starlink gk2nwd expands the same colours and counts in Character
    // Encoding. The Binary Encoding puts the count before the colour.
    std::string header = binaryCellHeader();
    header[17] = 2;
    header[19] = 0;
    const std::string data = "\x00\x01\x40\x00\xa0\x00\x00\x03\xc0\x00"s;
    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader = rasterReader(stream, "\x41\x3d"s + header + data);

    const cgm::CellArray array = std::get<cgm::CellArray>(*reader->next());

    checkIndices(array.grid, {1, 2, 2, 3, 3, 3});
}

TEST_CASE("Binary cell runs reject counts outside the current row", "[raster]")
{
    const int count = GENERATE(-1, 0, 4);
    std::string header = binaryCellHeader();
    header[19] = 0;
    std::string data = "\x00\x00\x01\x00"s;
    data[0] = static_cast<char>(count < 0 ? 255 : 0);
    data[1] = static_cast<char>(count);
    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader = rasterReader(stream, "\x41\x37"s + header + data);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE_METHOD(WriterFixture<cgm::Encoding::Binary>, "Binary cell runs round trip as expanded rows", "[raster]")
{
    const cgm::ColorRunGrid grid{3, 2, 2, {
        {{1, cgm::ColorIndex{2}}, {2, cgm::ColorIndex{1}}}, {{3, cgm::ColorIndex{0}}}}};
    writer->cellArrayRuns({0, 0}, {3, 2}, {3, 0}, grid);
    std::istringstream input;
    std::unique_ptr<cgm::MetafileReader> reader = rasterReader(input, stream.str());

    const cgm::CellArray array = std::get<cgm::CellArray>(*reader->next());

    checkIndices(array.grid, {2, 1, 1, 0, 0, 0});
}

TEST_CASE("Clear-text cell arrays repeat the last colour in a short row", "[raster]")
{
    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader = rasterReader(stream,
        "CELLARRAY (0,0) (3,2) (3,0) 3 2 7 (1, 2) (3);", cgm::Encoding::ClearText);

    const cgm::CellArray array = std::get<cgm::CellArray>(*reader->next());

    CHECK(array.grid.localPrecision == 7);
    checkIndices(array.grid, {1, 2, 2, 3, 3, 3});
}

TEST_CASE("Clear-text cell arrays reject invalid row and cell counts", "[raster]")
{
    const std::string data = GENERATE("1 2"s, "1 2 3 4"s, "() 1 2 3"s, "(1 2 3 4)"s, "(1) (2)"s);
    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader = rasterReader(stream,
        "CELLARRAY 0,0 3,1 3,0 3 1 0 " + data + ";", cgm::Encoding::ClearText);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE_METHOD(WriterFixture<cgm::Encoding::ClearText>, "Clear-text RGB cell arrays round trip at a local limit", "[raster]")
{
    writer->colorSelectionMode(cgm::ColorMode::Direct);
    stream.str("");
    const cgm::ColorGrid grid{2, 1, 300, {cgm::DirectColor{300, 20, 1}, cgm::DirectColor{1, 20, 300}}};
    writer->cellArray({0, 0}, {2, 1}, {2, 0}, grid);
    std::istringstream input;
    std::unique_ptr<cgm::MetafileReader> reader =
        rasterReader(input, stream.str(), cgm::Encoding::ClearText, "COLRMODE DIRECT;");

    const cgm::CellArray array = std::get<cgm::CellArray>(*reader->next());

    CHECK(array.grid.localPrecision == 300);
    checkDirectCells(array.grid, {{300, 20, 1}, {1, 20, 300}});
}

TEST_CASE("Real VDC cell-array origins round trip in each row representation", "[raster]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool alternateRows = GENERATE(false, true);
    const bool binary = encoding == cgm::Encoding::Binary;
    const cgm::RealVdcPoint p{0.25, 0.5};
    const cgm::RealVdcPoint q{0.75, 1.0};
    const cgm::RealVdcPoint r{0.75, 0.5};
    const std::uint32_t precision = binary ? 2 : 7;
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->vdcType(cgm::VdcType::Real);
    const std::string vdc = output.str();
    output.str("");
    if (!alternateRows)
        writer->cellArrayReal(p, q, r, {2, 1, precision, {cgm::ColorIndex{1}, cgm::ColorIndex{1}}});
    else if (binary)
        writer->cellArrayRunsReal(p, q, r, {2, 1, precision, {{{2, cgm::ColorIndex{1}}}}});
    else
        writer->cellArrayRowsReal(p, q, r, {2, 1, precision, {{cgm::ColorIndex{1}}}});
    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader = rasterReader(stream, output.str(), encoding, {}, vdc);

    const cgm::CellArray array = std::get<cgm::CellArray>(*reader->next());

    const auto coordinate = [binary](const cgm::RealVdcCoordinate &value) -> double {
        if (!binary)
            return std::get<double>(value);
        const cgm::FixedPointReal fixed = std::get<cgm::FixedPointReal>(value);
        return fixed.whole + std::ldexp(static_cast<double>(fixed.fraction), -32);
    };
    CHECK(coordinate(std::get<cgm::RealVdcPoint>(array.p).x) == 0.25);
    CHECK(coordinate(std::get<cgm::RealVdcPoint>(array.p).y) == 0.5);
    CHECK(coordinate(std::get<cgm::RealVdcPoint>(array.q).x) == 0.75);
    CHECK(coordinate(std::get<cgm::RealVdcPoint>(array.q).y) == 1.0);
    CHECK(coordinate(std::get<cgm::RealVdcPoint>(array.r).x) == 0.75);
    CHECK(coordinate(std::get<cgm::RealVdcPoint>(array.r).y) == 0.5);
    CHECK(array.grid.columns == 2);
    CHECK(array.grid.rows == 1);
    CHECK(array.grid.localPrecision == precision);
    checkIndices(array.grid, {1, 1});
}

TEST_CASE("Binary pattern tables read sub-octet entries across rows", "[raster]")
{
    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader = rasterReader(stream,
        "\x54\x0a\x00\x05\x00\x03\x00\x02\x00\x02\x6f\x90"s);

    const cgm::PatternTable pattern = std::get<cgm::PatternTable>(*reader->next());

    CHECK(pattern.index == 5);
    CHECK(pattern.grid.columns == 3);
    CHECK(pattern.grid.rows == 2);
    CHECK(pattern.grid.localPrecision == 2);
    checkIndices(pattern.grid, {1, 2, 3, 3, 2, 1});
}

TEST_CASE("Clear-text pattern tables read grouped rows", "[raster]")
{
    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader = rasterReader(stream,
        "PATTABLE 5 3 2 7 (1, 2) (3);", cgm::Encoding::ClearText);

    const cgm::PatternTable pattern = std::get<cgm::PatternTable>(*reader->next());

    checkIndices(pattern.grid, {1, 2, 2, 3, 3, 3});
}

TEST_CASE("Pattern tables reject inconsistent entry counts", "[raster]")
{
    using Case = std::tuple<cgm::Encoding, std::string>;
    const Case invalid = GENERATE(values<Case>({
        {cgm::Encoding::Binary, "\x54\x09\x00\x05\x00\x03\x00\x02\x00\x02\x6f\x00"s},
        {cgm::Encoding::Binary, "\x54\x0b\x00\x05\x00\x03\x00\x02\x00\x02\x6f\x90\x00\x00"s},
        {cgm::Encoding::ClearText, "PATTABLE 5 2 2 7 1 2 3;"},
        {cgm::Encoding::ClearText, "PATTABLE 5 2 1 7 1 2 3;"}}));
    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader = rasterReader(stream, std::get<1>(invalid), std::get<0>(invalid));

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Direct pattern rows round trip in both encodings", "[raster]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    const cgm::ColorGrid grid{2, 1, binary ? 2u : 3u, {cgm::DirectColor{3, 2, 1}, cgm::DirectColor{1, 2, 3}}};
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->colorSelectionMode(cgm::ColorMode::Direct);
    const std::string mode = output.str();
    output.str("");
    writer->patternTable(7, grid);
    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader = rasterReader(stream, output.str(), encoding, mode);

    const cgm::PatternTable pattern = std::get<cgm::PatternTable>(*reader->next());

    CHECK(pattern.index == 7);
    CHECK(pattern.grid.localPrecision == grid.localPrecision);
    checkDirectCells(pattern.grid, {{3, 2, 1}, {1, 2, 3}});
}

TEST_CASE("Packed cell array rejects a mismatched row length", "[raster]")
{
    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader =
        rasterReader(stream, "\x41\x34"s + binaryCellHeader());

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}
