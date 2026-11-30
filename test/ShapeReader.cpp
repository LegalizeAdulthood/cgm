#include "ReaderFixture.h"

#include <sstream>
#include <tuple>

using namespace cgm_test;

namespace
{
double vdcNumber(std::int64_t integer)
{
    return static_cast<double>(integer);
}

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
    ShapeInput(cgm::Encoding encoding, const std::string &body, bool real = false, int version = 1)
        : stream(document(encoding, body, real, version)), reader(cgm::createReader(stream, encoding))
    {
        readElements(*reader, real ? 6 : 5);
    }

    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader;

    static std::string document(cgm::Encoding encoding, const std::string &body, bool real, int version)
    {
        if (encoding == cgm::Encoding::Binary)
        {
            std::string descriptor = binaryMinimalDescriptor();
            descriptor[7] = static_cast<char>(version);
            return descriptor + (real ? "\x10\x62\x00\x01"s : ""s) + binaryFirstPictureBody() + body;
        }
        return "BEGMF ''; MFVERSION " + std::to_string(version) + "; MFELEMLIST '';"
            + (real ? "VDCTYPE REAL;" : "") + clearFirstPictureBody() + body;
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

    std::visit([real](const auto &points) {
        REQUIRE(points.size() == 2);
        CHECK(vdcNumber(points[0].x) == (real ? 0.25 : -1));
        CHECK(vdcNumber(points[1].x) == (real ? 0.75 : 3));
    }, line.points);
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

TEST_CASE("Open and closed arc decoders preserve the family layouts and closure", "[shapes]")
{
    const std::size_t kind = GENERATE(0, 1, 2);
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    const bool closed = GENERATE(false, true);
    const std::string integerBytes[][2] = {
        {"\x41\xac\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x01"s,
         "\x41\xce\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x01\x00\x00"s},
        {"\x41\xee\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x06\x00\x07"s,
         "\x42\x10\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x06\x00\x07\x00\x00"s},
        {"\x42\x54\x00\x01\x00\x02\x00\x03\x00\x02\x00\x01\x00\x04\x00\x05\x00\x06\x00\x07\x00\x08"s,
         "\x42\x76\x00\x01\x00\x02\x00\x03\x00\x02\x00\x01\x00\x04\x00\x05\x00\x06\x00\x07\x00\x08\x00\x00"s}};
    const std::string realBytes[][2] = {
        {"\x41\xb8\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\x20\x00"s,
         "\x41\xda\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\x20\x00\x00\x00"s},
        {"\x41\xfc\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\xc0\x00\x00\x00\xe0\x00"s,
         "\x42\x1e\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\xc0\x00\x00\x00\xe0\x00\x00\x00"s},
        {"\x42\x5f\x00\x28\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x40\x00\x00\x00\x20\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\xc0\x00\x00\x00\xe0\x00\x00\x01\x00\x00"s,
         "\x42\x7f\x00\x2a\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x40\x00\x00\x00\x20\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\xc0\x00\x00\x00\xe0\x00\x00\x01\x00\x00\x00\x00"s}};
    const std::string command[][2] = {{"ARC3PT", "ARC3PTCLOSE"}, {"ARCCTR", "ARCCTRCLOSE"}, {"ELLIPARC", "ELLIPARCCLOSE"}};
    const std::string integerText[] = {" (1,2) 3,4 5,1", " (1,2) (3,4) (5,6) 7", " (1,2) 3,2 1,4 (5,6) (7,8)"};
    const std::string realText[] = {" (.125,.25) .375,.5 .625,.125",
        " (.125,.25) (.375,.5) (.625,.75) .875", " (.125,.25) .375,.25 .125,.5 (.625,.75) (.875,1)"};
    const std::string body = binary ? (real ? realBytes[kind][closed] : integerBytes[kind][closed])
        : command[kind][closed] + (real ? realText[kind] : integerText[kind]) + (closed ? " PIE;" : ";");
    ShapeInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, body, real);

    const cgm::Element result = *input.reader->next();

    const std::optional<cgm::ArcClosure> expected =
        closed ? std::optional<cgm::ArcClosure>{cgm::ArcClosure::Pie} : std::nullopt;
    if (kind == 0)
    {
        const cgm::CircularArcThreePoint &arc = std::get<cgm::CircularArcThreePoint>(result);
        CHECK(vdcPointX(arc.start) == (real ? 0.125 : 1.0));
        CHECK(vdcPointY(arc.intermediate) == (real ? 0.5 : 4.0));
        CHECK(vdcPointX(arc.end) == (real ? 0.625 : 5.0));
        CHECK(arc.closure == expected);
    }
    else if (kind == 1)
    {
        const cgm::CircularArcCenter &arc = std::get<cgm::CircularArcCenter>(result);
        CHECK(vdcPointX(arc.center) == (real ? 0.125 : 1.0));
        CHECK(vdcPointY(arc.startVector) == (real ? 0.5 : 4.0));
        CHECK(vdcPointX(arc.endVector) == (real ? 0.625 : 5.0));
        CHECK(vdcNumber(arc.radius) == (real ? 0.875 : 7.0));
        CHECK(arc.closure == expected);
    }
    else
    {
        const cgm::EllipticalArc &arc = std::get<cgm::EllipticalArc>(result);
        CHECK(vdcPointX(arc.ellipse.center) == (real ? 0.125 : 1.0));
        CHECK(vdcPointX(arc.ellipse.firstAxis) == (real ? 0.375 : 3.0));
        CHECK(vdcPointY(arc.ellipse.secondAxis) == (real ? 0.5 : 4.0));
        CHECK(vdcPointX(arc.startVector) == (real ? 0.625 : 5.0));
        CHECK(vdcPointY(arc.endVector) == (real ? 1.0 : 8.0));
        CHECK(arc.closure == expected);
    }
}

TEST_CASE("Closed arcs require a valid closure operand", "[shapes]")
{
    const bool binary = GENERATE(false, true);
    const bool missing = GENERATE(false, true);
    const std::string command = binary
        ? (missing ? "\x41\xcc\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x01"s : "\x41\xce\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x01\x00\x02"s)
        : (missing ? "ARC3PTCLOSE 1,2 3,4 5,1;" : "ARC3PTCLOSE 1,2 3,4 5,1 UNKNOWN;");
    ShapeInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, command);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("A closed centre arc round trips a chord and its radius", "[shapes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->circularArcCenter({3, 4}, {5, -2}, {7, 8}, 9, cgm::ArcClosure::Chord);
    ShapeInput input(encoding, output.str());

    const cgm::CircularArcCenter arc = std::get<cgm::CircularArcCenter>(*input.reader->next());

    CHECK(arc.closure == cgm::ArcClosure::Chord);
    CHECK(std::get<std::int64_t>(arc.radius) == 9);
    CHECK(vdcPointY(arc.startVector) == -2);
}

TEST_CASE("Reversed centre arcs preserve the supplied arc directions", "[shapes]")
{
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    const std::string body = binary ? (real ? "\x42\x9c\x00\x00\x20\x00\x00\x00\x40\x00\x00\x00\x60\x00\x00\x00\x80\x00\x00\x00\xa0\x00\x00\x00\xc0\x00\x00\x00\xe0\x00"s : "\x42\x8e\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x06\x00\x07"s)
        : (real ? "ARCCTRREV (.125,.25) (.375,.5) (.625,.75) .875;" : "ARCCTRREV 1,2 3,4 5,6 7;");
    ShapeInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, body, real, 2);

    const cgm::CircularArcCenterReversed arc = std::get<cgm::CircularArcCenterReversed>(*input.reader->next());

    CHECK(vdcPointX(arc.center) == (real ? 0.125 : 1.0));
    CHECK(vdcPointY(arc.startVector) == (real ? 0.5 : 4.0));
    CHECK(vdcPointX(arc.endVector) == (real ? 0.625 : 5.0));
    CHECK(vdcNumber(arc.radius) == (real ? 0.875 : 7.0));
}

TEST_CASE("Version one rejects a reversed centre arc", "[shapes]")
{
    const bool binary = GENERATE(false, true);
    ShapeInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText,
        binary ? "\x42\x8e\x00\x01\x00\x02\x00\x03\x00\x04\x00\x05\x00\x06\x00\x07"s : "ARCCTRREV 1,2 3,4 5,6 7;");

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Writer and reader round trip a reversed centre arc", "[shapes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->metafileVersion(2);
    output.str("");
    writer->circularArcCenterReversed({3, 4}, {-2, 5}, {7, 8}, 9);
    ShapeInput input(encoding, output.str(), false, 2);

    const cgm::CircularArcCenterReversed arc = std::get<cgm::CircularArcCenterReversed>(*input.reader->next());

    CHECK(vdcPointX(arc.startVector) == -2);
    CHECK(vdcPointY(arc.endVector) == 8);
    CHECK(std::get<std::int64_t>(arc.radius) == 9);
}
