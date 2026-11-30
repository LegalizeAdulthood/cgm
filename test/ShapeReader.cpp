#include "ReaderFixture.h"

#include <sstream>

using namespace cgm_test;

namespace
{
struct ShapeInput
{
    ShapeInput(cgm::Encoding encoding, const std::string &body, bool real = false)
        : stream(document(encoding, body, real)), reader(cgm::createReader(stream, encoding))
    {
        readElements(*reader, real ? 6 : 5);
    }

    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader;

    static std::string document(cgm::Encoding encoding, const std::string &body, bool real)
    {
        if (encoding == cgm::Encoding::Binary)
            return binaryMinimalDescriptor() + (real ? "\x10\x62\x00\x01"s : ""s) + binaryFirstPictureBody() + body;
        return clearMinimalDescriptor() + (real ? "VDCTYPE REAL;" : "") + clearFirstPictureBody() + body;
    }
};
}

TEST_CASE("Disjoint polylines keep distinct endpoint pairs", "[shapes]")
{
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    std::string command;
    if (binary)
        command = real ? "\x40\x50\x00\x00\x40\x00\x00\x00\x80\x00\x00\x00\xc0\x00\x00\x01\x00\x00"s
            : "\x40\x48\xff\xff\x00\x02\x00\x03\x00\x04"s;
    else
        command = real ? "DISJTLINE .25,.5 .75,1;" : "DISJTLINE -1,2 3,4;";
    ShapeInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, command, real);

    const cgm::DisjointPolyline line = std::get<cgm::DisjointPolyline>(*input.reader->next());

    if (real)
    {
        const std::vector<cgm::RealVdcPoint> &points = std::get<std::vector<cgm::RealVdcPoint>>(line.points);
        REQUIRE(points.size() == 2);
        if (binary)
        {
            CHECK(std::get<cgm::FixedPointReal>(points[0].x).fraction == 0x40000000);
            CHECK(std::get<cgm::FixedPointReal>(points[1].x).fraction == 0xc0000000);
        }
        else
        {
            CHECK(std::get<double>(points[0].x) == 0.25);
            CHECK(std::get<double>(points[1].x) == 0.75);
        }
    }
    else
    {
        const std::vector<cgm::Point<std::int64_t>> &points =
            std::get<std::vector<cgm::Point<std::int64_t>>>(line.points);
        REQUIRE(points.size() == 2);
        CHECK(points[0].x == -1);
        CHECK(points[1].x == 3);
    }
}

TEST_CASE("Disjoint polylines reject incomplete line pairs", "[shapes]")
{
    const bool binary = GENERATE(false, true);
    ShapeInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, binary
        ? "\x40\x4c\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x06"s : "DISJTLINE 1,2 3,4 5,6;");

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Polygon sets retain the outgoing flag on each vertex", "[shapes]")
{
    const bool binary = GENERATE(false, true);
    ShapeInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, binary
        ? "\x41\x12\x00\x01\x00\x02\x00\x00\x00\x03\x00\x04\x00\x01\x00\x05\x00\x06\x00\x03"s
        : "POLYGONSET (1,2) INVIS (3,4) VIS (5,6) CLOSEVIS;");

    const cgm::PolygonSet polygon = std::get<cgm::PolygonSet>(*input.reader->next());

    REQUIRE(polygon.vertices.size() == 3);
    CHECK(polygon.vertices[0].edge == cgm::PolygonEdge::Invisible);
    CHECK(polygon.vertices[1].edge == cgm::PolygonEdge::Visible);
    CHECK(polygon.vertices[2].edge == cgm::PolygonEdge::CloseVisible);
    CHECK(std::get<cgm::Point<std::int64_t>>(polygon.vertices[2].point).y == 6);
}

TEST_CASE("A binary polygon set round trips a vertex split across partitions", "[shapes]")
{
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, cgm::Encoding::Binary);
    std::vector<cgm::PolygonVertex<int>> vertices(1707, {{1, 2}, cgm::PolygonEdge::Invisible});
    vertices.back() = {{9, 11}, cgm::PolygonEdge::CloseVisible};
    writer->polygonSet(vertices);
    ShapeInput input(cgm::Encoding::Binary, output.str());

    const cgm::PolygonSet polygon = std::get<cgm::PolygonSet>(*input.reader->next());

    REQUIRE(polygon.vertices.size() == vertices.size());
    CHECK(std::get<cgm::Point<std::int64_t>>(polygon.vertices.back().point).x == 9);
    CHECK(std::get<cgm::Point<std::int64_t>>(polygon.vertices.back().point).y == 11);
    CHECK(polygon.vertices.back().edge == cgm::PolygonEdge::CloseVisible);
}

TEST_CASE("Incremental primitives accumulate deltas from the preceding point", "[shapes]")
{
    const std::string name = GENERATE("INCRLINE", "INCRDISJTLINE", "INCRMARKER", "INCRPOLYGON");
    ShapeInput input(cgm::Encoding::ClearText, name + " (5,7), (2,-3) -1,4 (3,2);");

    const cgm::Element primitive = *input.reader->next();

    const auto points = [](const cgm::Element &element) -> std::vector<cgm::Point<std::int64_t>> {
        if (const cgm::IntegerPolyline *line = std::get_if<cgm::IntegerPolyline>(&element))
            return line->points;
        if (const cgm::DisjointPolyline *line = std::get_if<cgm::DisjointPolyline>(&element))
            return std::get<std::vector<cgm::Point<std::int64_t>>>(line->points);
        if (const cgm::Polymarker *marks = std::get_if<cgm::Polymarker>(&element))
            return std::get<std::vector<cgm::Point<std::int64_t>>>(marks->points);
        return std::get<std::vector<cgm::Point<std::int64_t>>>(std::get<cgm::Polygon>(element).points);
    }(primitive);
    REQUIRE(points.size() == 4);
    CHECK(points[0].x == 5);
    CHECK(points[1].y == 4);
    CHECK(points[2].x == 6);
    CHECK(points[3].x == 9);
    CHECK(points[3].y == 10);
}

TEST_CASE("Incremental polygon sets retain flags after reconstructing real coordinates", "[shapes]")
{
    ShapeInput input(cgm::Encoding::ClearText,
        "INCRPOLYGONSET .125,.25 VIS .25,.125 INVIS .25,.5 CLOSEVIS;", true);

    const cgm::PolygonSet set = std::get<cgm::PolygonSet>(*input.reader->next());

    REQUIRE(set.vertices.size() == 3);
    CHECK(set.vertices[0].edge == cgm::PolygonEdge::Visible);
    CHECK(set.vertices[1].edge == cgm::PolygonEdge::Invisible);
    CHECK(set.vertices[2].edge == cgm::PolygonEdge::CloseVisible);
    CHECK(std::get<double>(std::get<cgm::RealVdcPoint>(set.vertices[1].point).x) == 0.375);
    CHECK(std::get<double>(std::get<cgm::RealVdcPoint>(set.vertices[2].point).y) == 0.875);
}

TEST_CASE("Incremental integer points reject a coordinate sum that overflows", "[shapes]")
{
    ShapeInput input(cgm::Encoding::ClearText,
        "VDCINTEGERPREC -9223372036854775808 9223372036854775807; INCRLINE 9223372036854775807,0 1,0;");
    readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("An incremental clear-text line round trips as absolute positions", "[shapes]")
{
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, cgm::Encoding::ClearText);
    writer->polylineIncremental({{2, 3}, {{1, 2}, {-1, -3}}});
    ShapeInput input(cgm::Encoding::ClearText, output.str());

    const cgm::IntegerPolyline line = std::get<cgm::IntegerPolyline>(*input.reader->next());

    REQUIRE(line.points.size() == 3);
    CHECK(line.points[1].x == 3);
    CHECK(line.points[1].y == 5);
    CHECK(line.points[2].x == 2);
    CHECK(line.points[2].y == 2);
}
