#include "WriterFixture.h"
#include "AnnexFixture.h"
#include "TileFixture.h"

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

TEST_CASE("Segment names have an independent signed binary width", "[scopes]")
{
    ScopeOutput out(true);
    out.writer->intPrecisionBinary(8);
    out.writer->indexPrecisionBinary(32);
    out.stream.str("");

    out.writer->namePrecisionBinary(24);
    out.writer->segmentPriorityExtent(2, 99);
    out.writer->beginSegment(-3);
    out.writer->endSegment();

    CHECK(out.stream.str() == "\x12\x01\x18\x00\x12\x42\x02\x63\x00\xc3\xff\xff\xfd\x00\x00\xe0"s);
}

TEST_CASE("Global descriptor and picture segments restore their enclosing states", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);

    out.writer->beginSegment(1);
    out.writer->polyline({{1, 2}, {3, 4}});
    out.writer->endSegment();
    out.writer->beginPicture("p");
    out.writer->beginSegment(2);
    out.writer->beginFigure();
    out.writer->endFigure();
    out.writer->endSegment();
    out.writer->beginPictureBody();
    out.writer->beginSegment(3);
    out.writer->endSegment();

    CHECK_NOTHROW(out.writer->endPicture());
    CHECK_NOTHROW(out.writer->endMetafile());
}

TEST_CASE("Version two rejects segments in the picture descriptor", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.writer->beginPicture("p");
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->beginSegment(3), std::logic_error);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("COPY SEGMENT orders the name matrix translations and flag", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.writer->beginSegment(-3);
    out.writer->endSegment();
    out.beginPicture();
    out.stream.str("");
    const cgm::SegmentTransform matrix{{1.0, 0.5, -0.25, 2.0}, cgm::Point<std::int64_t>{7, -8}};

    out.writer->copySegment(-3, matrix, true);

    CHECK(out.stream.str() == (binary
        ? "\x80\x38\xff\xfd\x00\x01\x00\x00\x00\x00\x80\x00\xff\xff\xc0\x00\x00\x02\x00\x00"
          "\x00\x07\xff\xf8\x00\x01"s
        : "CopySeg -3 1 0.5 -0.25 2 7 -8 Yes;\n"));
}

TEST_CASE("Inheritance filters write the ordered selectors and final setting", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.beginPicture();
    out.stream.str("");

    out.writer->inheritanceFilter({cgm::InheritanceSelector::Linetype, cgm::InheritanceSelector::AllLine},
        cgm::InheritanceSource::Segment);
    out.writer->clipInheritance(cgm::ClipInheritance::Intersection);

    CHECK(out.stream.str() == (binary ? "\x80\x46\x00\x01\x00\x40\x00\x01\x80\x62\x00\x01"s
        : "InhFilter LINETYPE ALLLINE Seg;\nClipInh Intersection;\n"));
}

TEST_CASE("An empty inheritance selector list writes nothing", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.beginPicture();
    out.stream.str("");

    CHECK_THROWS_AS(out.writer->inheritanceFilter({}, cgm::InheritanceSource::Segment), std::invalid_argument);

    CHECK(out.stream.str().empty());
}

TEST_CASE("Segment attributes emit their independent operands", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.writer->beginSegment(-3);
    out.stream.str("");
    const cgm::SegmentTransform matrix{{1.0, 0.5, -0.25, 2.0}, cgm::Point<std::int64_t>{7, -8}};

    out.writer->segmentTransformation(-3, matrix);
    out.writer->segmentHighlighting(-3, true);
    out.writer->segmentDisplayPriority(-3, 9);
    out.writer->segmentPickPriority(-3, 12);

    CHECK(out.stream.str() == (binary
        ? "\x80\x96\xff\xfd\x00\x01\x00\x00\x00\x00\x80\x00\xff\xff\xc0\x00\x00\x02\x00\x00"
          "\x00\x07\xff\xf8\x80\xa4\xff\xfd\x00\x01\x80\xc4\xff\xfd\x00\x09\x80\xe4\xff\xfd\x00\x0c"s
        : "SegTran -3 1 0.5 -0.25 2 7 -8;\nSegHighl -3 Highl;\nSegDispPri -3 9;\nSegPickPri -3 12;\n"));
}

TEST_CASE("Segment attributes cannot change after the first primitive", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.writer->beginSegment(3);
    out.writer->polyline({{1, 2}, {3, 4}});
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->segmentHighlighting(3, true), std::logic_error);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Clipping mode controls have distinct element codes", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.beginPicture();
    out.stream.str("");

    out.writer->lineClippingMode(cgm::ClippingMode::LocusThenShape);
    out.writer->markerClippingMode(cgm::ClippingMode::Shape);
    out.writer->edgeClippingMode(cgm::ClippingMode::Locus);

    CHECK(out.stream.str() == (binary ? "\x30\xe2\x00\x02\x31\x02\x00\x01\x31\x22\x00\x00"s
        : "LineClipMode LocusThenShape;\nMarkerClipMode Shape;\nEdgeClipMode Locus;\n"));
}

TEST_CASE("Clipping mode controls are out of place in the picture descriptor", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.writer->beginPicture("p");
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->lineClippingMode(cgm::ClippingMode::Shape), std::logic_error);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Transparency controls retain the colour form even when disabled", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const bool direct = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.writer->beginPicture("p");
    out.writer->colorSelectionMode(direct ? cgm::ColorMode::Direct : cgm::ColorMode::Indexed);
    out.writer->beginPictureBody();
    out.stream.str("");
    const cgm::ColorValue color = direct ? cgm::ColorValue{cgm::DirectColor{2, 4, 6}} : cgm::ColorValue{cgm::ColorIndex{5}};

    out.writer->auxiliaryColor(color);
    out.writer->transparency(false);
    out.writer->transparentCellColor(false, color);

    if (binary)
        CHECK(out.stream.str() == (direct
            ? "\x30\x63\x02\x04\x06\x00\x30\x82\x00\x00\x32\x85\x00\x00\x02\x04\x06\x00"s
            : "\x30\x61\x05\x00\x30\x82\x00\x00\x32\x83\x00\x00\x05\x00"s));
    else
        CHECK(out.stream.str() == (direct ? "AuxColr 2 4 6;\nTransparency Off;\nTranspCellColr Off 2 4 6;\n"
            : "AuxColr 5;\nTransparency Off;\nTranspCellColr Off 5;\n"));
}

TEST_CASE("Protection regions encode an index and restore the picture body", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.stream.str("");

    out.writer->beginProtectionRegion(7);
    out.writer->newRegion();
    out.writer->endProtectionRegion();
    out.writer->protectionRegionIndicator(7, cgm::ProtectionRegionMode::Shield);

    CHECK(out.stream.str() == (binary ? "\x01\xa2\x00\x07\x31\x40\x01\xc0\x32\x24\x00\x07\x00\x03"s
        : "BegProtRegion 7;\nNewRegion;\nEndProtRegion;\nProtRegion 7 3;\n"));
}

TEST_CASE("A protection region rejects a nested figure and marker", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.writer->beginProtectionRegion(7);
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->beginFigure(), std::logic_error);
    CHECK_THROWS_AS(out.writer->polymarker({{1, 2}}), std::logic_error);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Compound line and text paths emit their own delimiters", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const bool textPath = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.stream.str("");

    if (textPath)
        out.writer->beginCompoundTextPath();
    else
        out.writer->beginCompoundLine();
    out.writer->polyline({{1, 2}, {3, 4}});
    if (textPath)
        out.writer->endCompoundTextPath();
    else
        out.writer->endCompoundLine();
    out.writer->generalizedTextPathMode(cgm::GeneralizedTextPathMode::AxisTangential);

    CHECK(out.stream.str() == (binary
        ? (textPath ? "\x02\x20"s : "\x01\xe0"s) + "\x40\x28\x00\x01\x00\x02\x00\x03\x00\x04"s
          + (textPath ? "\x02\x40"s : "\x02\x00"s) + "\x32\x42\x00\x02"s
        : (textPath ? "BegCompoTextPath;\n"s : "BegCompoLine;\n"s) + "Line 1,2 3,4;\n"
          + (textPath ? "EndCompoTextPath;\n" : "EndCompoLine;\n") + "GenTextPathMode Axis;\n"));
}

TEST_CASE("Compound paths reject a mismatched terminator", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.writer->beginCompoundLine();
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->endCompoundTextPath(), std::logic_error);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Primitive context and pick names use name precision", "[scopes]")
{
    ScopeOutput out(true);
    out.writer->namePrecisionBinary(24);
    out.beginPicture();
    out.stream.str("");

    out.writer->savePrimitiveContext(-4);
    out.writer->pickIdentifier(-5);
    out.writer->restorePrimitiveContext(-4);

    CHECK(out.stream.str() == "\x31\x63\xff\xff\xfc\x00\x54\x83\xff\xff\xfb\x00\x31\x83\xff\xff\xfc\x00"s);
}

TEST_CASE("A restored context keeps the current colour mode for later operands", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.beginPicture();
    out.writer->savePrimitiveContext(4);
    out.writer->colorSelectionMode(cgm::ColorMode::Direct);
    out.stream.str("");

    out.writer->restorePrimitiveContext(4);
    out.writer->lineColor(cgm::DirectColor{1, 2, 3});

    CHECK(out.stream.str() == (binary ? "\x31\x82\x00\x04\x50\x83\x01\x02\x03\x00"s
        : "ResPrimCont 4;\nLineColr 1 2 3;\n"));
}

TEST_CASE("A context saved outside a segment is unavailable inside it", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.beginPicture();
    out.writer->savePrimitiveContext(7);
    out.writer->beginSegment(3);
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->restorePrimitiveContext(7), std::logic_error);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Line caps retain both index operands", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.stream.str("");

    out.writer->lineCap(3, 2);

    CHECK(out.stream.str() == (binary ? "\x54\xa4\x00\x03\x00\x02"s : "LineCap 3 2;\n"));
}

TEST_CASE("An advanced line attribute requires version three", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.beginPicture();
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->edgeJoin(2), std::logic_error);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Line definitions encode a dash list in the active width mode", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const bool absolute = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.writer->beginPicture("p");
    if (absolute)
        out.writer->lineWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    out.stream.str("");

    out.writer->lineAndEdgeTypeDefinition(-7, 1, {3, 0});

    CHECK(out.stream.str() == (binary ? (absolute
        ? "\x22\x28\xff\xf9\x00\x01\x00\x03\x00\x00"s
        : "\x22\x2a\xff\xf9\x00\x01\x00\x00\x00\x03\x00\x00"s)
        : "LineEdgeTypeDef -7 1 3 0;\n"));
}

TEST_CASE("A line definition requires dash elements", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.writer->beginPicture("p");
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->lineAndEdgeTypeDefinition(-1, 1, {}), std::invalid_argument);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Triangular interiors encode signed geometry and three reference colours", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.stream.str("");

    out.writer->interpolatedInterior(cgm::InterpolationStyle::Triangular, {-2, 0, 0, 2}, {},
        {cgm::ColorIndex{1}, cgm::ColorIndex{2}, cgm::ColorIndex{3}});

    CHECK(out.stream.str() == (binary ? "\x55\x6f\x00\x03\xff\xfe\x00\x00\x00\x00\x00\x02\x00\x00\x01\x02\x03\x00"s
        : "InterpInt 3 -2 0 0 2 0 1 2 3;\n"));
}

TEST_CASE("Interpolated interiors require the style-dependent colour count", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->interpolatedInterior(cgm::InterpolationStyle::Parallel, {1, 0}, {1.0},
        {cgm::ColorIndex{1}}), std::invalid_argument);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Hatch style definitions write two counted parallel lists", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.writer->beginPicture("p");
    out.stream.str("");

    out.writer->hatchStyleDefinition(-1, cgm::HatchStyle::Crosshatch, {1, 0, 0, -1}, 6, {2, 3}, {1, 2});

    CHECK(out.stream.str() == (binary ? "\x22\x58\xff\xff\x00\x01\x00\x01\x00\x00\x00\x00\xff\xff"
        "\x00\x06\x00\x02\x00\x02\x00\x03\x00\x01\x00\x02"s
        : "HatchStyleDef -1 CrossHatch 1 0 0 -1 6 2 2 3 1 2;\n"));
}

TEST_CASE("Geometric patterns encode a previously defined segment name and extent", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.writer->beginSegment(-2);
    out.writer->endSegment();
    out.writer->beginPicture("p");
    out.stream.str("");

    out.writer->geometricPatternDefinition(7, -2, cgm::Point<std::int64_t>{0, 0}, cgm::Point<std::int64_t>{10, 11});

    CHECK(out.stream.str() == (binary ? "\x22\x6c\x00\x07\xff\xfe\x00\x00\x00\x00\x00\x0a\x00\x0b"s
        : "GeoPatDef 7 -2 0 0 10 11;\n"));
}

TEST_CASE("Text score types encode ordered pairs of index and flag", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.stream.str("");

    out.writer->textScoreType({{1, true}, {4, false}});

    CHECK(out.stream.str() == (binary ? "\x55\x28\x00\x01\x00\x01\x00\x04\x00\x00"s
        : "TextScoreType 1 On 4 Off;\n"));
}

TEST_CASE("Restricted text types encode an index", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.stream.str("");

    out.writer->restrictedTextType(6);

    CHECK(out.stream.str() == (binary ? "\x55\x42\x00\x06"s : "RestrTextType 6;\n"));
}

TEST_CASE("Structured records encode nested groups and fixed strings", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    const std::shared_ptr<const cgm::StructuredDataRecord> child =
        std::make_shared<cgm::StructuredDataRecord>(cgm::StructuredDataRecord{
            {{cgm::SdrType::FixedString, {std::string("glyph")}}}});
    const cgm::StructuredDataRecord record{{
        {cgm::SdrType::Integer, {std::int64_t{8}, std::int64_t{-2}}},
        {cgm::SdrType::Record, {child}}}};

    const std::string encoded = out.writer->encodeStructuredDataRecord(record);

    CHECK(encoded == (binary
        ? "\x00\x06\x00\x02\x00\x08\xff\xfe\x00\x01\x00\x01\x0a\x00\x0e\x00\x01\x05glyph"s
        : "6 2 8 -2 1 1 '14 1 \"glyph\"'"));
}

TEST_CASE("Structured record enumerations use their encoding-specific form", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    const cgm::SdrValue value = binary ? cgm::SdrValue{std::int64_t{1}} : cgm::SdrValue{std::string("ON")};
    const cgm::StructuredDataRecord record{{{cgm::SdrType::Enumeration, {value}}}};

    const std::string encoded = out.writer->encodeStructuredDataRecord(record);

    CHECK(encoded == (binary ? "\x00\x05\x00\x01\x00\x01"s : "5 1 ON"));
}

TEST_CASE("CMYK colour extents write four components per endpoint", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.stream.str("");

    out.writer->colorModel(cgm::ColorModel::CMYK);
    out.writer->colorValueExtent(cgm::DirectColor{0, 1, 2, 3}, cgm::DirectColor{4, 5, 6, 7});

    CHECK(out.stream.str() == (binary ? "\x12\x62\x00\x04\x11\x48\x00\x01\x02\x03\x04\x05\x06\x07"s
        : "ColrModel 4;\nColrValueExt 0 1 2 3 4 5 6 7;\n"));
}

TEST_CASE("A CMYK direct colour requires its black component", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.writer->colorModel(cgm::ColorModel::CMYK);
    out.writer->beginPicture("p");
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->backgroundColor(cgm::DirectColor{1, 2, 3}), std::invalid_argument);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Reference white calibration has both zero-count lists in wire order", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    cgm::ColorCalibration calibration;
    calibration.selection = cgm::ColorCalibrationSelection::ReferenceWhite;
    calibration.referenceWhite[0] = 1.0;
    out.stream.str("");

    out.writer->colorCalibration(calibration);

    std::string clearExpected = "ColrCalib 2 1";
    for (int i = 0; i < 22; ++i)
        clearExpected += " 0";
    clearExpected += ";\n";
    CHECK(out.stream.str() == (binary ? "\x12\x9f\x00\x5a\x00\x02\x00\x01\x00\x00"s
        + std::string(84, '\0') : clearExpected));
}

TEST_CASE("Calibration rejects a selection incompatible with the colour model", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    cgm::ColorCalibration calibration;
    calibration.selection = cgm::ColorCalibrationSelection::WhiteAndGrid;
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->colorCalibration(calibration), std::invalid_argument);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Font property records use fixed strings for font family", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    const cgm::FontProperty property{4, 2, {{{cgm::SdrType::FixedString, {std::string("Sans")}}}}};
    out.stream.str("");

    out.writer->fontProperties({property});

    CHECK(out.stream.str() == (binary ? "\x12\xae\x00\x04\x00\x02\x09\x00\x0e\x00\x01\x04Sans"s
        : "FontProp 4 2 \"14 1 'Sans'\";\n"));
}

TEST_CASE("Glyph mapping encodes a multioctet code and the parallel glyph run", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    const cgm::GlyphMapping mapping{2, {cgm::CharacterSetType::Standard94, "B"}, 2, {{3, {1, 2}, 257}}};
    out.stream.str("");

    out.writer->glyphMapping(mapping);

    CHECK(out.stream.str() == (binary ? "\x12\xda\x00\x02\x00\x00\x01" "B\x00\x02\x00\x01\x0f"
        "\x00\x12\x00\x03\x03\x01\x02\x00\x13\x00\x01\x00\x00\x01\x01"s
        : "GlyphMap 2 Std94 \"B\" 2 1 \"18 2 3 258 19 1 257\";\n"));
}

TEST_CASE("Picture directories encode explicitly supplied locations", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 4);
    out.stream.str("");

    out.writer->pictureDirectory(cgm::DirectoryLocationType::Unsigned16, {{"p", 258, 0}});

    CHECK(out.stream.str() == (binary ? "\x13\x08\x00\x01\x01p\x01\x02\x00\x00"s : "PicDir UI16 \"p\" 258 0;\n"));
}

TEST_CASE("Maximum VDC extents encode two VDC points", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.stream.str("");

    out.writer->maximumVdcExtent(cgm::Point<std::int64_t>{-1, -2}, cgm::Point<std::int64_t>{3, 4});

    CHECK(out.stream.str() == (binary ? "\x12\x28\xff\xff\xff\xfe\x00\x03\x00\x04"s : "MaxVDCExt -1 -2 3 4;\n"));
}

TEST_CASE("Scaled pattern size uses signed general real vectors with integer VDC", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.writer->interiorStyleSpecificationMode(cgm::SpecificationMode::Scaled);
    out.stream.str("");

    out.writer->patternSizeReal({1.5, -0.5}, {2.0, 0.0});

    CHECK(out.stream.str() == (binary
        ? "\x54\x30\x00\x01\x80\x00\xff\xff\x80\x00\x00\x02\x00\x00\x00\x00\x00\x00"s
        : "PatSize 1.5 -0.5 2 0;\n"));
}

TEST_CASE("Advanced edge caps are illegal inside a figure", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.writer->beginFigure();
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->edgeCap(2, 3), std::logic_error);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("A hyperbolic arc requires metafile version three", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary);
    out.beginPicture();
    const std::string prefix = out.stream.str();
    const cgm::VdcPoint origin = cgm::Point<std::int64_t>{0, 0};
    const cgm::VdcPoint first = cgm::Point<std::int64_t>{1, 0};
    const cgm::VdcPoint second = cgm::Point<std::int64_t>{0, 1};

    CHECK_THROWS_AS(out.writer->hyperbolicArc(origin, first, second, first, second), std::logic_error);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Non-uniform splines accept the corrected inclusive end knot", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.stream.str("");
    const cgm::SplineCurve curve{2, {cgm::Point<std::int64_t>{0, 0}, cgm::Point<std::int64_t>{1, 1}},
        {0.0, 0.0, 1.0, 1.0}, 0.0, 1.0};

    out.writer->nonUniformBSpline(curve);

    CHECK(out.stream.str() == (binary
        ? "\x43\x1f\x00\x24\x00\x02\x00\x02\x00\x00\x00\x00\x00\x01\x00\x01"s
            + std::string(8, '\0') + "\x00\x01\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00\x01\x00\x00"s
        : "NUB 2 2 0 0 1 1 0 0 1 1 0 1;\n"));
}

TEST_CASE("Continuous Bezier chains require three points after the first curve", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    const std::string prefix = out.stream.str();
    const std::vector<cgm::VdcPoint> points(5, cgm::Point<std::int64_t>{0, 0});

    CHECK_THROWS_AS(out.writer->polyBezier(cgm::BezierContinuity::Continuous, points), std::invalid_argument);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Symbol libraries write length-aware fixed names", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.stream.str("");

    out.writer->symbolLibraryList({"A \"B\"", "C"});

    CHECK(out.stream.str() == (binary ? "\x12\xe8\x05" "A \"B\"\x01" "C"s
        : "SymbolLibList \"A \"\"B\"\"\" \"C\";\n"));
}

TEST_CASE("Symbol size writes the scale flag and two VDC dimensions", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.stream.str("");

    out.writer->symbolSize(cgm::SymbolScale::Both, std::int64_t{3}, std::int64_t{4});

    CHECK(out.stream.str() == (binary ? "\x56\x46\x00\x02\x00\x03\x00\x04"s : "SymbolSize Both 3 4;\n"));
}

TEST_CASE("Symbol index and positions are independently encoded", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.stream.str("");

    out.writer->polySymbol(7, {cgm::Point<std::int64_t>{3, 4}, cgm::Point<std::int64_t>{5, 6}});

    CHECK(out.stream.str() == (binary ? "\x43\x6a\x00\x07\x00\x03\x00\x04\x00\x05\x00\x06"s
        : "Symbol 7 3 4 5 6;\n"));
}

TEST_CASE("Incremental symbols keep their first point and relative deltas", "[scopes]")
{
    ScopeOutput out(false, 3);
    out.beginPicture();
    out.stream.str("");

    out.writer->polySymbolIncremental(7, {cgm::Point<std::int64_t>{3, 4}, {cgm::Point<std::int64_t>{2, -1}}});

    CHECK(out.stream.str() == "IncrSymbol 7 3 4 2 -1;\n");
}

TEST_CASE("Tile array metadata keeps path and line operands in wire order", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    out.stream.str("");
    const cgm::TileArrayDefinition tile{cgm::Point<std::int64_t>{1, 2}, cgm::TilePathDirection::Degrees90,
        cgm::TileLineDirection::Degrees270, {2, 3, 1.0, 0, 6}, {1, 2, 2.0, 0, 2}};

    out.writer->beginTileArray(tile);

    CHECK(out.stream.str() == (binary
        ? "\x02\x7f\x00\x20\x00\x01\x00\x02\x00\x01\x00\x01\x00\x02\x00\x01\x00\x03\x00\x02"
          "\x00\x01\x00\x00\x00\x02\x00\x00\x00\x00\x00\x00\x00\x06\x00\x02"s
        : "BegTileArray 1 2 90 270 2 1 3 2 1 2 0 0 6 2;\n"));
}

TEST_CASE("A tile array cannot end until its declared tile count is written", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    const cgm::TileArrayDefinition tile{cgm::Point<std::int64_t>{0, 0}, cgm::TilePathDirection::Degrees0,
        cgm::TileLineDirection::Degrees90, {1, 1, 1.0, 0, 1}, {1, 1, 1.0, 0, 1}};
    out.writer->beginTileArray(tile);
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->endTileArray(), std::logic_error);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Bitmap tiles encode zero row padding and the native terminal alignment", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    const cgm::TileArrayDefinition array{cgm::Point<std::int64_t>{0, 0}, cgm::TilePathDirection::Degrees0,
        cgm::TileLineDirection::Degrees90, {1, 3, 1.0, 0, 3}, {1, 1, 1.0, 0, 1}};
    out.writer->beginTileArray(array);
    out.stream.str("");

    out.writer->bitonalTile({{cgm::TileCompression::Bitmap, 4, {}, {{0xa0}, 4}},
        cgm::ColorIndex{0}, cgm::ColorIndex{1}});

    CHECK(out.stream.str() == (binary ? "\x43\x89\x00\x05\x00\x04\x00\x01\x00\xa0\x00\x00"s
        : "BitonalTile 5 4 0 1 \"\" A;\n"));
}

TEST_CASE("Writing the final tile permits the tile array to close", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    const cgm::TileArrayDefinition array{cgm::Point<std::int64_t>{0, 0}, cgm::TilePathDirection::Degrees0,
        cgm::TileLineDirection::Degrees90, {1, 1, 1.0, 0, 1}, {1, 1, 1.0, 0, 1}};
    out.writer->beginTileArray(array);
    out.writer->tile({{cgm::TileCompression::NullBackground, 0, {}, {{}, 0}}, 0});

    CHECK_NOTHROW(out.writer->endTileArray());
}

TEST_CASE("Opaque compressed tile payloads are emitted byte for byte", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    const cgm::TileArrayDefinition array{cgm::Point<std::int64_t>{0, 0}, cgm::TilePathDirection::Degrees0,
        cgm::TileLineDirection::Degrees90, {1, 1, 1.0, 0, 1}, {1, 1, 1.0, 0, 1}};
    out.writer->beginTileArray(array);
    out.stream.str("");

    out.writer->bitonalTile({{cgm::TileCompression::T6, 0, {}, {{0x12, 0x34, 0x56, 0x78}, 32}},
        cgm::ColorIndex{0}, cgm::ColorIndex{1}});

    CHECK(out.stream.str() == (binary
        ? "\x43\x8b\x00\x02\x00\x00\x00\x01\x00\x12\x34\x56\x78\x00"s
        : "BitonalTile 2 0 0 1 \"\" 12345678;\n"));
}

TEST_CASE("A version four application structure can delimit a nonfinal text substring", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 4);
    out.beginPicture();
    out.writer->text({0, 0}, cgm::TextFlag::NotFinal, "a");
    out.writer->beginApplicationStructure("s", "text", cgm::ApplicationInheritance::StateList);
    out.writer->applicationStructureAttribute("role", {});
    out.writer->beginApplicationStructureBody();
    out.writer->appendText(cgm::TextFlag::NotFinal, "b");

    out.writer->endApplicationStructure();

    CHECK_NOTHROW(out.writer->appendText(cgm::TextFlag::Final, "c"));
}

TEST_CASE("Application structure attributes follow their opening delimiter", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 4);
    out.beginPicture();
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->applicationStructureAttribute("role", {}), std::logic_error);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("Application structure directories encode explicit picture-relative locations", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 4);
    out.writer->beginPicture("p");
    out.stream.str("");

    out.writer->applicationStructureDirectory(cgm::DirectoryLocationType::Unsigned8, {{"s", 200}});

    CHECK(out.stream.str() == (binary ? "\x22\x85\x00\x00\x01s\xc8\x00"s : "APSDir UI8 \"s\" 200;\n"));
}

TEST_CASE("Clear text can be written standalone or with ISO 2022 transitions", "[scopes]")
{
    const bool wrapped = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = wrapped
        ? cgm::create(output, cgm::Iso2022ClearText{'X'}) : cgm::create(output, cgm::Encoding::ClearText);

    writer->beginMetafile("m");
    writer->metafileVersion(1);
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    writer->endMetafile();

    const std::string expected = "BegMF \"m\";\nMFVersion 1;\nMFElemList \"\";\nEndMF;\n";
    CHECK(output.str() == (wrapped ? "\x1b%X"s + expected + "\x1b%@" : expected));
}

TEST_CASE("Annex-derived complete metafiles have the expected wire representation", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);

    writer->beginMetafile("Example 1");
    writer->metafileVersion(1);
    writer->metafileElementList(std::vector<cgm::ElementId>{{4, 1}});
    writer->beginPicture("Test");
    writer->beginPictureBody();
    writer->polyline({{0, 2}, {1, 3}, {2, 1}, {0, 2}});
    writer->endPicture();
    writer->endMetafile();

    CHECK(stream.str() == (binary ? cgm_test::binaryAnnexMetafile()
        : "BegMF \"Example 1\";\nMFVersion 1;\nMFElemList \"Line\";\nBegPic \"Test\";\nBegPicBody;\n"
          "Line 0,2 1,3 2,1 0,2;\nEndPic;\nEndMF;\n"));
}

TEST_CASE("Run-length tiles emit the run count precision record", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeOutput out(binary, 3);
    out.beginPicture();
    const cgm::TileArrayDefinition array{cgm::Point<std::int64_t>{0, 0}, cgm::TilePathDirection::Degrees0,
        cgm::TileLineDirection::Degrees90, {1, 3, 1.0, 0, 3}, {1, 1, 1.0, 0, 1}};
    out.writer->beginTileArray(array);
    out.stream.str("");
    const cgm::StructuredDataRecord parameters{{{cgm::SdrType::Integer, {std::int64_t{2}}}}};

    out.writer->bitonalTile({{cgm::TileCompression::RunLength, 0, parameters, {{0xe0}, 3}},
        cgm::ColorIndex{0}, cgm::ColorIndex{1}});

    CHECK(out.stream.str() == (binary
        ? "\x43\x8f\x00\x06\x00\x00\x00\x01\x06\x00\x06\x00\x01\x00\x02\xe0\x00\x00"s
        : "BitonalTile 6 0 0 1 \"6 1 2\" E;\n"));
}

TEST_CASE("COPY SEGMENT cannot use a picture-body name inside an independent structure", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const bool nested = GENERATE(false, true);
    ScopeOutput out(binary, 4);
    out.beginPicture();
    out.writer->beginSegment(4);
    out.writer->endSegment();
    out.writer->beginApplicationStructure("outer", "t", cgm::ApplicationInheritance::ApplicationStructure);
    out.writer->beginApplicationStructureBody();
    if (nested)
    {
        out.writer->beginApplicationStructure("inner", "t", cgm::ApplicationInheritance::StateList);
        out.writer->beginApplicationStructureBody();
    }
    const cgm::SegmentTransform identity{{1.0, 0.0, 0.0, 1.0}, cgm::Point<std::int64_t>{0, 0}};
    const std::string prefix = out.stream.str();

    CHECK_THROWS_AS(out.writer->copySegment(4, identity, false), std::invalid_argument);

    CHECK(out.stream.str() == prefix);
}

TEST_CASE("COPY SEGMENT accepts names visible to the application's inherited context", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const int before = GENERATE(0, 1, 2);
    ScopeOutput out(binary, 4);
    if (before >= 1)
        out.writer->beginPicture("p");
    if (before == 2)
        out.writer->beginPictureBody();
    out.writer->beginSegment(4);
    out.writer->endSegment();
    if (before == 0)
        out.writer->beginPicture("p");
    if (before < 2)
        out.writer->beginPictureBody();
    const cgm::ApplicationInheritance inheritance = before == 2
        ? cgm::ApplicationInheritance::StateList : cgm::ApplicationInheritance::ApplicationStructure;
    out.writer->beginApplicationStructure("s", "t", inheritance);
    out.writer->beginApplicationStructureBody();
    const cgm::SegmentTransform identity{{1.0, 0.0, 0.0, 1.0}, cgm::Point<std::int64_t>{0, 0}};

    CHECK_NOTHROW(out.writer->copySegment(4, identity, false));
}

namespace
{
struct SingleTileOutput : ScopeOutput
{
    explicit SingleTileOutput(bool binary) : ScopeOutput(binary, 3) {}

    void beginTile(cgm::ColorMode mode)
    {
        writer->beginPicture("p");
        writer->colorSelectionMode(mode);
        writer->beginPictureBody();
        writer->beginTileArray(cgm_test::singleCellTileArray());
        stream.str("");
    }
};

}

TEST_CASE("Packed tile writes reject indexes above the maximum palette index", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const bool runs = GENERATE(false, true);
    SingleTileOutput out(binary);
    out.writer->maximumColorIndex(2);
    out.beginTile(cgm::ColorMode::Indexed);
    const cgm::TileBitstream bits = runs ? cgm::TileBitstream{{0x98}, 5} : cgm::TileBitstream{{0x30}, 4};
    const cgm::ColorTile tile{cgm_test::singleCellTilePayload(runs, bits), binary ? 4u : 15u};

    CHECK_THROWS_AS(out.writer->tile(tile), std::invalid_argument);

    CHECK(out.stream.str().empty());
}

TEST_CASE("Packed clear-text tile writes reject components above the local limit", "[scopes]")
{
    const bool runs = GENERATE(false, true);
    SingleTileOutput out(false);
    out.beginTile(cgm::ColorMode::Direct);
    const cgm::TileBitstream bits = runs ? cgm::TileBitstream{{0x9c, 0x80}, 10}
        : cgm::TileBitstream{{0x39, 0x00}, 9};
    const cgm::ColorTile tile{cgm_test::singleCellTilePayload(runs, bits), 5};

    CHECK_THROWS_AS(out.writer->tile(tile), std::invalid_argument);

    CHECK(out.stream.str().empty());
}

TEST_CASE("Packed tile writes accept a colour index at the palette limit", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const bool runs = GENERATE(false, true);
    SingleTileOutput out(binary);
    out.writer->maximumColorIndex(2);
    out.beginTile(cgm::ColorMode::Indexed);
    const cgm::TileBitstream bits = runs ? cgm::TileBitstream{{0x90}, 5} : cgm::TileBitstream{{0x20}, 4};
    const cgm::ColorTile tile{cgm_test::singleCellTilePayload(runs, bits), binary ? 4u : 15u};

    CHECK_NOTHROW(out.writer->tile(tile));
}

TEST_CASE("Registered binary tiles preserve the supplied signed precision operand", "[scopes]")
{
    const int precision = GENERATE(3, -3);
    SingleTileOutput out(true);
    out.beginTile(cgm::ColorMode::Indexed);
    cgm::ColorTile tile{{static_cast<cgm::TileCompression>(7), 0, {}, {{0xde, 0xad}, 16}}, 0};
    tile.localColorPrecision = precision;

    out.writer->tile(tile);

    CHECK(out.stream.str() == (precision > 0 ? "\x43\xa9\x00\x07\x00\x00\x00\x03\x00\xde\xad\x00"s
        : "\x43\xa9\x00\x07\x00\x00\xff\xfd\x00\xde\xad\x00"s));
}
