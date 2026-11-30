#include "WriterFixture.h"

#include <catch2/catch.hpp>
#include <tuple>

using namespace std::string_literals;

TEST_CASE("Disjoint polylines emit pairs of VDC endpoints", "[shapes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);

    writer->disjointPolyline({{-1, 2}, {3, 4}, {5, -6}, {7, 8}});

    CHECK(output.str() == (encoding == cgm::Encoding::Binary
        ? "\x40\x50\xff\xff\x00\x02\x00\x03\x00\x04\x00\x05\xff\xfa\x00\x07\x00\x08"s
        : "DisjtLine -1,2 3,4 5,-6 7,8;\n"));
}

TEST_CASE("Disjoint polylines reject incomplete pairs before writing", "[shapes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const std::size_t count = GENERATE(0, 1, 3);
    const std::vector<cgm::Point<int>> endpoints(count, {1, 2});
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);

    CHECK_THROWS_AS(writer->disjointPolyline(endpoints), std::invalid_argument);

    CHECK(output.str().empty());
}

TEST_CASE("Polygon sets encode each real vertex next to its edge flag", "[shapes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->vdcType(cgm::VdcType::Real);
    output.str("");
    using Edge = cgm::PolygonEdge;

    writer->polygonSetReal({{{0.0, 0.0}, Edge::Invisible}, {{0.25, 0.5}, Edge::Visible},
        {{0.75, 1.0}, Edge::CloseInvisible}});

    CHECK(output.str() == (encoding == cgm::Encoding::Binary
        ? "\x41\x1e\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
          "\x00\x00\x40\x00\x00\x00\x80\x00\x00\x01"
          "\x00\x00\xc0\x00\x00\x01\x00\x00\x00\x02"s
        : "PolygonSet 0,0 Invis 0.25,0.5 Vis 0.75,1 CloseInvis;\n"));
}

TEST_CASE("Binary partition framing preserves a split vertex and flag", "[shapes]")
{
    WriterFixture<cgm::Encoding::Binary> fixture;
    std::vector<cgm::PolygonVertex<int>> vertices(1707, {{1, 2}, cgm::PolygonEdge::Invisible});
    vertices.back() = {{9, 11}, cgm::PolygonEdge::CloseVisible};

    fixture.writer->polygonSet(vertices);

    const std::string bytes = fixture.stream.str();
    CHECK(bytes.substr(0, 4) == "\x41\x1f\xa8\x00"s);
    CHECK(bytes.substr(10240) == "\x00\x09\x00\x0b\x00\x02\x00\x03"s);
}

TEST_CASE("Clear-text incremental lists keep the first point and signed deltas", "[shapes]")
{
    using List = cgm::IncrementalList<cgm::Point<int>>;
    using Method = void (cgm::MetafileWriter::*)(const List &);
    const std::tuple<Method, std::string> sample = GENERATE(table<Method, std::string>({
        {&cgm::MetafileWriter::polylineIncremental, "IncrLine"},
        {&cgm::MetafileWriter::disjointPolylineIncremental, "IncrDisjtLine"},
        {&cgm::MetafileWriter::polymarkerIncremental, "IncrMarker"},
        {&cgm::MetafileWriter::polygonIncremental, "IncrPolygon"}}));
    WriterFixture<cgm::Encoding::ClearText> fixture;
    const List list{{5, 7}, {{2, -3}, {-1, 4}, {3, 2}}};

    (fixture.writer.get()->*std::get<0>(sample))(list);

    CHECK(fixture.stream.str() == std::get<1>(sample) + " 5,7 2,-3 -1,4 3,2;\n");
}

TEST_CASE("Clear-text incremental polygon sets keep flags on the real deltas", "[shapes]")
{
    using Edge = cgm::PolygonEdge;
    WriterFixture<cgm::Encoding::ClearText> fixture;
    fixture.writer->vdcType(cgm::VdcType::Real);
    fixture.stream.str("");

    fixture.writer->polygonSetIncrementalReal({{{0.125, 0.25}, Edge::Visible},
        {{{0.25, 0.125}, Edge::Invisible}, {{0.25, 0.5}, Edge::CloseVisible}}});

    CHECK(fixture.stream.str() == "IncrPolygonSet 0.125,0.25 Vis 0.25,0.125 Invis 0.25,0.5 CloseVis;\n");
}

TEST_CASE("Rectangles circles and ellipses write their individual VDC layouts", "[shapes]")
{
    const int kind = GENERATE(0, 1, 2);
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output,
        binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    if (real)
        writer->vdcType(cgm::VdcType::Real);
    output.str("");
    const std::string binaryInteger[] = {
        "\x41\x68\xff\xff\x00\x02\x00\x03\x00\x04"s,
        "\x41\x86\x00\x01\x00\x02\x00\x05"s,
        "\x42\x2c\x00\x01\x00\x02\x00\x03\x00\x02\x00\x01\x00\x04"s};
    const std::string binaryReal[] = {
        "\x41\x70\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\xc0\x00\x00\x01\x00\x00"s,
        "\x41\x8c\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x80\x00"s,
        "\x42\x38\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x80\x00\x00\x00\x40\x00\x00\x00\x20\x00\x00\x00\xc0\x00"s};
    const std::string clearInteger[] = {"Rect -1,2 3,4;\n", "Circle 1,2 5;\n", "Ellipse 1,2 3,2 1,4;\n"};
    const std::string clearReal[] = {"Rect 0.125,0.25 0.75,1;\n", "Circle 0.125,0.25 0.5;\n",
        "Ellipse 0.125,0.25 0.5,0.25 0.125,0.75;\n"};

    if (kind == 0 && real)
        writer->rectangleReal({0.125, 0.25}, {0.75, 1.0});
    else if (kind == 0)
        writer->rectangle({-1, 2}, {3, 4});
    else if (kind == 1 && real)
        writer->circleReal({0.125, 0.25}, 0.5);
    else if (kind == 1)
        writer->circle({1, 2}, 5);
    else if (real)
        writer->ellipseReal({0.125, 0.25}, {0.5, 0.25}, {0.125, 0.75});
    else
        writer->ellipse({1, 2}, {3, 2}, {1, 4});

    CHECK(output.str() == (binary ? (real ? binaryReal[kind] : binaryInteger[kind])
        : (real ? clearReal[kind] : clearInteger[kind])));
}

TEST_CASE("Circle radii and coincident ellipse points are rejected before writing", "[shapes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool circle = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);

    if (circle)
        CHECK_THROWS_AS(writer->circle({1, 2}, -1), std::invalid_argument);
    else
        CHECK_THROWS_AS(writer->ellipse({1, 2}, {3, 4}, {3, 4}), std::invalid_argument);

    CHECK(output.str().empty());
}

TEST_CASE("Arc writers append closure only to closed primitives", "[shapes]")
{
    const std::size_t kind = GENERATE(0, 1, 2);
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    const bool closed = GENERATE(false, true);
    const std::optional<cgm::ArcClosure> closure = closed ? std::optional<cgm::ArcClosure>{cgm::ArcClosure::Chord} : std::nullopt;
    const std::string integerBytes[][2] = {
        {"\x41\xac\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x01"s,
         "\x41\xce\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x01\x00\x01"s},
        {"\x41\xee\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x06\x00\x07"s,
         "\x42\x10\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x06\x00\x07\x00\x01"s},
        {"\x42\x54\x00\x01\x00\x02\x00\x03\x00\x02\x00\x01\x00\x04\x00\x05\x00\x06\x00\x07\x00\x08"s,
         "\x42\x76\x00\x01\x00\x02\x00\x03\x00\x02\x00\x01\x00\x04\x00\x05\x00\x06\x00\x07\x00\x08\x00\x01"s}};
    const std::string realBytes[][2] = {
        {"\x41\xb8\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\x20\x00"s,
         "\x41\xda\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\x20\x00\x00\x01"s},
        {"\x41\xfc\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\xc0\x00\x00\x00\xe0\x00"s,
         "\x42\x1e\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\xc0\x00\x00\x00\xe0\x00\x00\x01"s},
        {"\x42\x5f\x00\x28\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x40\x00\x00\x00\x20\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\xc0\x00\x00\x00\xe0\x00\x00\x01\x00\x00"s,
         "\x42\x7f\x00\x2a\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x40\x00\x00\x00\x20\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\xc0\x00\x00\x00\xe0\x00\x00\x01\x00\x00\x00\x01"s}};
    const std::string command[][2] = {{"Arc3Pt", "Arc3PtClose"}, {"ArcCtr", "ArcCtrClose"}, {"EllipArc", "EllipArcClose"}};
    const std::string integerText[] = {" 1,2 3,4 5,1", " 1,2 3,4 5,6 7", " 1,2 3,2 1,4 5,6 7,8"};
    const std::string realText[] = {" 0.125,0.25 0.375,0.5 0.625,0.125",
        " 0.125,0.25 0.375,0.5 0.625,0.75 0.875", " 0.125,0.25 0.375,0.25 0.125,0.5 0.625,0.75 0.875,1"};
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output,
        binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    if (real)
        writer->vdcType(cgm::VdcType::Real);
    output.str("");

    if (kind == 0 && real)
        writer->circularArcThreePointReal({0.125, 0.25}, {0.375, 0.5}, {0.625, 0.125}, closure);
    else if (kind == 0)
        writer->circularArcThreePoint({1, 2}, {3, 4}, {5, 1}, closure);
    else if (kind == 1 && real)
        writer->circularArcCenterReal({0.125, 0.25}, {0.375, 0.5}, {0.625, 0.75}, 0.875, closure);
    else if (kind == 1)
        writer->circularArcCenter({1, 2}, {3, 4}, {5, 6}, 7, closure);
    else if (real)
        writer->ellipticalArcReal({0.125, 0.25}, {0.375, 0.25}, {0.125, 0.5}, {0.625, 0.75}, {0.875, 1.0}, closure);
    else
        writer->ellipticalArc({1, 2}, {3, 2}, {1, 4}, {5, 6}, {7, 8}, closure);

    CHECK(output.str() == (binary ? (real ? realBytes[kind][closed] : integerBytes[kind][closed])
        : command[kind][closed] + (real ? realText[kind] : integerText[kind]) + (closed ? " Chord;\n" : ";\n")));
}

TEST_CASE("Invalid closure is rejected before any arc bytes are written", "[shapes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);

    CHECK_THROWS_AS(writer->circularArcThreePoint({1, 2}, {3, 4}, {5, 1},
        static_cast<cgm::ArcClosure>(2)), std::invalid_argument);

    CHECK(output.str().empty());
}

TEST_CASE("Binary arcs reject vectors that round down to zero", "[shapes]")
{
    WriterFixture<cgm::Encoding::Binary> fixture;
    fixture.writer->vdcType(cgm::VdcType::Real);
    fixture.stream.str("");

    CHECK_THROWS_AS(fixture.writer->circularArcCenterReal({0.25, 0.5},
        {0x1p-20, 0.0}, {0.5, 0.25}, 0.75), std::invalid_argument);

    CHECK(fixture.stream.str().empty());
}

TEST_CASE("Reversed centre arcs keep the centre vectors and radius in order", "[shapes]")
{
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output,
        binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->metafileVersion(2);
    if (real)
        writer->vdcType(cgm::VdcType::Real);
    output.str("");

    if (real)
        writer->circularArcCenterReversedReal({0.125, 0.25}, {0.375, 0.5}, {0.625, 0.75}, 0.875);
    else
        writer->circularArcCenterReversed({1, 2}, {3, 4}, {5, 6}, 7);

    CHECK(output.str() == (binary ? (real ? "\x42\x9c\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\xc0\x00\x00\x00\xe0\x00"s : "\x42\x8e\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x06\x00\x07"s)
        : (real ? "ArcCtrRev 0.125,0.25 0.375,0.5 0.625,0.75 0.875;\n" : "ArcCtrRev 1,2 3,4 5,6 7;\n")));
}

TEST_CASE("Reversed centre arcs require version two or later", "[shapes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);

    CHECK_THROWS_AS(writer->circularArcCenterReversed({1, 2}, {3, 4}, {5, 6}, 7), std::logic_error);

    CHECK(output.str().empty());
}
