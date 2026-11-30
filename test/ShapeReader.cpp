#include "ReaderFixture.h"

#include <sstream>
#include <tuple>

using namespace cgm_test;

namespace
{
double vdcNumber(cgm::FixedPointReal fixed)
{
    return fixed.whole + fixed.fraction / 4294967296.0;
}

template<typename... Alternatives>
double vdcNumber(const std::variant<Alternatives...> &number)
{
    return std::visit([](auto value) -> double {
        if constexpr (std::is_same_v<decltype(value), cgm::FixedPointReal>)
            return vdcNumber(value);
        else
            return static_cast<double>(value);
    }, number);
}

double vdcPointX(const cgm::VdcPoint &point)
{
    if (const cgm::RealVdcPoint *real = std::get_if<cgm::RealVdcPoint>(&point))
        return vdcNumber(real->x);
    return static_cast<double>(std::get<cgm::Point<std::int64_t>>(point).x);
}

double vdcPointY(const cgm::VdcPoint &point)
{
    if (const cgm::RealVdcPoint *real = std::get_if<cgm::RealVdcPoint>(&point))
        return vdcNumber(real->y);
    return static_cast<double>(std::get<cgm::Point<std::int64_t>>(point).y);
}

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

TEST_CASE("Rectangle corners retain their input order", "[shapes]")
{
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    const std::string command = binary
        ? (real ? "\x41\x70\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\xc0\x00\x00\x01\x00\x00"s : "\x41\x68\xff\xff\x00\x02\x00\x03\x00\x04"s)
        : (real ? "RECT (.125,.25) (.75,1);" : "RECT -1,2 3,4;");
    ShapeInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, command, real);

    const cgm::Rectangle rectangle = std::get<cgm::Rectangle>(*input.reader->next());

    if (real)
    {
        const cgm::RealVdcRectangle points = std::get<cgm::RealVdcRectangle>(rectangle.corners);
        CHECK(vdcNumber(points[0].x) == 0.125);
        CHECK(vdcNumber(points[1].y) == 1.0);
    }
    else
    {
        const cgm::IntegerVdcRectangle points = std::get<cgm::IntegerVdcRectangle>(rectangle.corners);
        CHECK(points[0].x == -1);
        CHECK(points[1].y == 4);
    }
}

TEST_CASE("Circle radius is a separate scalar at VDC precision", "[shapes]")
{
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    const std::string command = binary
        ? (real ? "\x41\x8c\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x80\x00"s : "\x41\x86\x00\x01\x00\x02\x00\x05"s)
        : (real ? "CIRCLE (.125,.25) .5;" : "CIRCLE 1,2 5;");
    ShapeInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, command, real);

    const cgm::Circle circle = std::get<cgm::Circle>(*input.reader->next());

    CHECK(vdcPointX(circle.center) == (real ? 0.125 : 1.0));
    CHECK(vdcNumber(circle.radius) == (real ? 0.5 : 5.0));
}

TEST_CASE("Ellipse decoding identifies both conjugate endpoints", "[shapes]")
{
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    const std::string command = binary
        ? (real ? "\x42\x38\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x80\x00\x00\x00\x40\x00\x00\x00\x20\x00\x00\x00\xc0\x00"s : "\x42\x2c\x00\x01\x00\x02\x00\x03\x00\x02\x00\x01\x00\x04"s)
        : (real ? "ELLIPSE (.125,.25) (.5,.25) (.125,.75);" : "ELLIPSE 1,2 3,2 1,4;");
    ShapeInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, command, real);

    const cgm::Ellipse ellipse = std::get<cgm::Ellipse>(*input.reader->next());

    CHECK(vdcPointX(ellipse.center) == (real ? 0.125 : 1.0));
    CHECK(vdcPointX(ellipse.firstAxis) == (real ? 0.5 : 3.0));
    CHECK(vdcPointY(ellipse.secondAxis) == (real ? 0.75 : 4.0));
}

TEST_CASE("Primitive decoders reject missing or invalid geometry", "[shapes]")
{
    const bool binary = GENERATE(false, true);
    using Sample = std::tuple<std::string, std::string>;
    const Sample sample = GENERATE(values<Sample>({
        {"\x41\x64\x00\x01\x00\x02"s, "RECT 1,2;"},
        {"\x41\x86\x00\x01\x00\x02\xff\xff"s, "CIRCLE 1,2 -1;"},
        {"\x42\x2c\x00\x01\x00\x02\x00\x03\x00\x04\x00\x03\x00\x04"s, "ELLIPSE 1,2 3,4 3,4;"}}));
    ShapeInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText,
        binary ? std::get<0>(sample) : std::get<1>(sample));

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Circle geometry round trips in both encodings", "[shapes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->vdcType(cgm::VdcType::Real);
    output.str("");
    writer->circleReal({0.25, 0.125}, 0.75);
    ShapeInput input(encoding, output.str(), true);

    const cgm::Circle circle = std::get<cgm::Circle>(*input.reader->next());

    CHECK(vdcPointX(circle.center) == 0.25);
    CHECK(vdcPointY(circle.center) == 0.125);
    CHECK(vdcNumber(circle.radius) == 0.75);
}
