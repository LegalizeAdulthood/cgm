#include "WriterFixture.h"

#include <catch2/catch.hpp>

using namespace std::string_literals;

namespace
{
struct ScopeOutput
{
    explicit ScopeOutput(bool binary, int version = 2)
        : writer(cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText))
    {
        writer->beginMetafile("m");
        writer->metafileVersion(version);
        writer->metafileElementList(std::vector<cgm::ElementId>{});
    }

    void beginPicture()
    {
        writer->beginPicture("p");
        writer->beginPictureBody();
    }

    std::ostringstream stream;
    std::unique_ptr<cgm::MetafileWriter> writer;
};
}

TEST_CASE("A figure emits region boundaries and connecting edges", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.beginPicture();
    out.stream.str("");

    out.writer->beginFigure();
    out.writer->polyline({{1, 2}, {3, 4}});
    out.writer->connectingEdge();
    out.writer->newRegion();
    out.writer->newRegion();
    out.writer->endFigure();

    CHECK(out.stream.str() == (binary
        ? "\x01\x00\x40\x28\x00\x01\x00\x02\x00\x03\x00\x04\x42\xa0\x31\x40\x31\x40\x01\x20"s
        : "BegFigure;\nLine 1,2 3,4;\nConnEdge;\nNewRegion;\nNewRegion;\nEndFigure;\n"));
}

TEST_CASE("Figure state rejects nesting and unrelated primitives", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.beginPicture();
    out.writer->beginFigure();
    const std::string before = out.stream.str();

    CHECK_THROWS_AS(out.writer->beginFigure(), std::logic_error);
    CHECK_THROWS_AS(out.writer->polymarker({{1, 2}}), std::logic_error);
    CHECK_THROWS_AS(out.writer->endPicture(), std::logic_error);

    CHECK(out.stream.str() == before);
    out.writer->endFigure();
    CHECK_NOTHROW(out.writer->polymarker({{1, 2}}));
}
