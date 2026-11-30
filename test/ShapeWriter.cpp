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
