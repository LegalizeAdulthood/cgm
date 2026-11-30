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
