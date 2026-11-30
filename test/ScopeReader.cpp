#include "ReaderFixture.h"
#include "AnnexFixture.h"
#include "TileFixture.h"

#include <sstream>

using namespace cgm_test;

namespace
{
std::unique_ptr<cgm::MetafileWriter> scopeWriter(
    std::ostream &output, cgm::Encoding encoding, int version)
{
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(version);
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    return writer;
}

struct ScopeInput
{
    ScopeInput(bool binary, const std::string &commands, int version = 2, bool picture = true)
        : stream(document(binary, commands, version, picture)),
          reader(cgm::createReader(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText))
    {
        readElements(*reader, picture ? 5 : 3);
    }

    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader;

private:
    static std::string document(bool binary, const std::string &commands, int version, bool picture)
    {
        if (binary)
        {
            std::string descriptor = binaryMinimalDescriptor();
            descriptor[7] = static_cast<char>(version);
            return descriptor + (picture ? binaryFirstPictureBody() : "") + commands;
        }
        return "BEGMF ''; MFVERSION " + std::to_string(version) + "; MFELEMLIST '';"
            + (picture ? clearFirstPictureBody() : "") + commands;
    }
};
}

TEST_CASE("Figures read multiple regions and restore the picture body", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x01\x00\x40\x28\x00\x01\x00\x02\x00\x03\x00\x04\x42\xa0\x31\x40\x31\x40\x01\x20"
          "\x40\x64\x00\x01\x00\x02"s
        : "BEGFIGURE; LINE 1,2 3,4; CONNEDGE; NEWREGION; NEWREGION; ENDFIGURE; MARKER 1,2;");

    CHECK(std::holds_alternative<cgm::BeginFigure>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::IntegerPolyline>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::ConnectingEdge>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::NewRegion>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::NewRegion>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::EndFigure>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::Polymarker>(*input.reader->next()));
}

TEST_CASE("Invalid commands fail inside an open figure", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x01\x00\x00\xa0"s : "BEGFIGURE; ENDPIC;");
    readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("A figure round trips its scope", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->beginMetafile("m");
    writer->metafileVersion(2);
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->beginFigure();
    writer->newRegion();
    writer->endFigure();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader =
        cgm::createReader(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    readElements(*reader, 5);

    const cgm::Element begin = *reader->next();
    const cgm::Element region = *reader->next();
    const cgm::Element end = *reader->next();

    CHECK(std::holds_alternative<cgm::BeginFigure>(begin));
    CHECK(std::holds_alternative<cgm::NewRegion>(region));
    CHECK(std::holds_alternative<cgm::EndFigure>(end));
}

TEST_CASE("The reader uses name width independently of integer and index widths", "[scopes]")
{
    ScopeInput input(true, "\x10\x82\x00\x08\x10\xc1\x20\x00\x12\x01\x18\x00\x12\x42\x02\x63"
        "\x00\xc3\xff\xff\xfd\x00\x00\xe0"s, 2, false);
    readElements(*input.reader, 2);

    const cgm::NamePrecision precision = std::get<cgm::NamePrecision>(*input.reader->next());
    const cgm::SegmentPriorityExtent extent = std::get<cgm::SegmentPriorityExtent>(*input.reader->next());
    const cgm::BeginSegment segment = std::get<cgm::BeginSegment>(*input.reader->next());

    CHECK(std::get<cgm::BinaryIntegerPrecision>(precision.value).width == 24);
    CHECK(extent.minimum == 2);
    CHECK(extent.maximum == 99);
    CHECK(segment.name == -3);
    CHECK(std::holds_alternative<cgm::EndSegment>(*input.reader->next()));
}

TEST_CASE("Global and local segments round trip and restore the enclosing state", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = scopeWriter(output, encoding, 3);
    if (!binary)
        writer->namePrecisionClearText(-400, 400);
    writer->beginSegment(-5);
    writer->beginFigure();
    writer->endFigure();
    writer->endSegment();
    writer->beginPicture("p");
    writer->beginSegment(6);
    writer->endSegment();
    writer->beginPictureBody();
    writer->beginSegment(7);
    writer->endSegment();
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, binary ? 3 : 4);

    CHECK(std::get<cgm::BeginSegment>(*reader->next()).name == -5);
    readElements(*reader, 3);
    CHECK(std::holds_alternative<cgm::BeginPicture>(*reader->next()));
    CHECK(std::get<cgm::BeginSegment>(*reader->next()).name == 6);
    CHECK(std::holds_alternative<cgm::EndSegment>(*reader->next()));
    CHECK(std::holds_alternative<cgm::BeginPictureBody>(*reader->next()));
    CHECK(std::get<cgm::BeginSegment>(*reader->next()).name == 7);
    CHECK(std::holds_alternative<cgm::EndSegment>(*reader->next()));
    CHECK(std::holds_alternative<cgm::EndPicture>(*reader->next()));
}

TEST_CASE("The reader rejects a segment in a version two picture descriptor", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x00\x62\x01p\x00\xc2\x00\x03"s : "BEGPIC 'p'; BEGSEG 3;", 2, false);
    readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("COPY SEGMENT retains the name and matrix in field order", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x00\xc2\xff\xfd\x00\xe0\x00\x62\x01p\x00\x80"
          "\x80\x38\xff\xfd\x00\x01\x00\x00\x00\x00\x80\x00\xff\xff\xc0\x00\x00\x02\x00\x00"
          "\x00\x07\xff\xf8\x00\x01"s
        : "BEGSEG -3; ENDSEG; BEGPIC 'p'; BEGPICBODY; COPYSEG -3 1 .5 -.25 2 7 -8 YES;", 2, false);
    readElements(*input.reader, 4);

    const cgm::CopySegment copy = std::get<cgm::CopySegment>(*input.reader->next());

    CHECK(copy.name == -3);
    CHECK(copy.applySegmentTransform);
    CHECK(std::get<cgm::Point<std::int64_t>>(copy.transform.translation).y == -8);
    if (binary)
    {
        CHECK(std::get<cgm::FixedPointReal>(copy.transform.linear[1]).fraction == 0x80000000);
        CHECK(std::get<cgm::FixedPointReal>(copy.transform.linear[2]).whole == -1);
    }
    else
    {
        CHECK(std::get<double>(copy.transform.linear[1]) == 0.5);
        CHECK(std::get<double>(copy.transform.linear[2]) == -0.25);
    }
}

TEST_CASE("Inheritance filter selectors keep their order", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x80\x46\x00\x01\x00\x40\x00\x01\x80\x62\x00\x01"s
        : "INHFILTER LINETYPE, ALLLINE, SEG; CLIPINH INTERSECTION;");

    const cgm::InheritanceFilter filter = std::get<cgm::InheritanceFilter>(*input.reader->next());

    CHECK(filter.selectors == std::vector<cgm::InheritanceSelector>{cgm::InheritanceSelector::Linetype,
        cgm::InheritanceSelector::AllLine});
    CHECK(filter.source == cgm::InheritanceSource::Segment);
    CHECK(std::get<cgm::ClipInheritance>(*input.reader->next()) == cgm::ClipInheritance::Intersection);
}

TEST_CASE("Segment attributes retain distinct values", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x00\xc2\xff\xfd\x80\x96\xff\xfd\x00\x01\x00\x00\x00\x00\x80\x00\xff\xff\xc0\x00"
          "\x00\x02\x00\x00\x00\x07\xff\xf8\x80\xa4\xff\xfd\x00\x01\x80\xc4\xff\xfd\x00\x09"
          "\x80\xe4\xff\xfd\x00\x0c\x00\xe0"s
        : "BEGSEG -3; SEGTRAN -3 1 .5 -.25 2 7 -8; SEGHIGHL -3 HIGHL; SEGDISPPRI -3 9; SEGPICKPRI -3 12; ENDSEG;",
        2, false);
    readElements(*input.reader, 1);

    const cgm::SegmentTransformation transformation = std::get<cgm::SegmentTransformation>(*input.reader->next());
    const cgm::SegmentHighlighting highlighting = std::get<cgm::SegmentHighlighting>(*input.reader->next());
    const cgm::SegmentDisplayPriority display = std::get<cgm::SegmentDisplayPriority>(*input.reader->next());
    const cgm::SegmentPickPriority pick = std::get<cgm::SegmentPickPriority>(*input.reader->next());

    CHECK(transformation.name == -3);
    CHECK(std::get<cgm::Point<std::int64_t>>(transformation.transform.translation).y == -8);
    CHECK(highlighting.highlighted);
    CHECK(display.priority == 9);
    CHECK(pick.priority == 12);
}

TEST_CASE("Segment attributes cannot name a different open segment", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x00\xc2\x00\x03\x80\xa4\x00\x02\x00\x01"s
        : "BEGSEG 3; SEGHIGHL 2 HIGHL;", 2, false);
    readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("A segment definition and its later copy round trip", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = scopeWriter(output, encoding, 2);
    writer->beginSegment(4);
    writer->segmentDisplayPriority(4, 27);
    writer->endSegment();
    const std::string segment = output.str();
    output.str("");

    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->copySegment(4, {{1.0, 0.0, 0.0, 1.0}, cgm::Point<std::int64_t>{2, 3}}, true);
    std::istringstream stream(segment + output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 4);

    const cgm::SegmentDisplayPriority priority = std::get<cgm::SegmentDisplayPriority>(*reader->next());
    readElements(*reader, 3);
    const cgm::CopySegment copy = std::get<cgm::CopySegment>(*reader->next());

    CHECK(priority.priority == 27);
    CHECK(copy.name == priority.name);
    CHECK(copy.applySegmentTransform);
}

TEST_CASE("Line marker and edge clipping controls update separate picture defaults", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("");
    writer->metafileVersion(2);
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    writer->metafileDefaultsReplacement([](cgm::MetafileWriter &defaults) {
        defaults.lineClippingMode(cgm::ClippingMode::LocusThenShape);
        defaults.markerClippingMode(cgm::ClippingMode::Shape);
        defaults.edgeClippingMode(cgm::ClippingMode::Locus);
    });
    writer->beginPicture("p");
    writer->beginPictureBody();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::BeginPictureBody body = std::get<cgm::BeginPictureBody>(*reader->next());

    CHECK(body.clippingModes.line == cgm::ClippingMode::LocusThenShape);
    CHECK(body.clippingModes.marker == cgm::ClippingMode::Shape);
    CHECK(body.clippingModes.edge == cgm::ClippingMode::Locus);
}

TEST_CASE("Clipping control readers validate the enumeration", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x30\xe2\x00\x03"s : "LINECLIPMODE UNKNOWN;");

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Transparency readers retain control flags and selected colours", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x30\x61\x05\x00\x30\x82\x00\x00\x32\x83\x00\x01\x06\x00"s
        : "AUXCOLR 5; TRANSPARENCY OFF; TRANSPCELLCOLR ON 6;", 3);

    const cgm::AuxiliaryColor auxiliary = std::get<cgm::AuxiliaryColor>(*input.reader->next());
    const cgm::Transparency transparency = std::get<cgm::Transparency>(*input.reader->next());
    const cgm::TransparentCellColor cell = std::get<cgm::TransparentCellColor>(*input.reader->next());

    CHECK(std::get<cgm::ColorIndex>(auxiliary.color).value == 5);
    CHECK_FALSE(transparency.enabled);
    CHECK(cell.enabled);
    CHECK(std::get<cgm::ColorIndex>(cell.color).value == 6);
}

TEST_CASE("An off transparent-cell control still requires its colour operand", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x32\x82\x00\x00"s : "TRANSPCELLCOLR OFF;", 3);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("A direct transparent-cell colour round trips when disabled", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->metafileVersion(3);
    output.str("");
    writer->colorSelectionMode(cgm::ColorMode::Direct);
    writer->transparentCellColor(false, cgm::DirectColor{2, 4, 6});
    ScopeInput input(binary, (binary ? "\x00\x62\x01p"s : "BEGPIC 'p';"s) + output.str(), 3, false);
    readElements(*input.reader, 2);

    const cgm::TransparentCellColor cell = std::get<cgm::TransparentCellColor>(*input.reader->next());

    CHECK_FALSE(cell.enabled);
    CHECK(std::get<cgm::DirectColor>(cell.color).blue == 6);
}

TEST_CASE("Protection regions restore the outer state and retain their indicator", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x01\xa2\x00\x07\x31\x40\x01\xc0\x32\x24\x00\x07\x00\x03"s
        : "BEGPROTREGION 7; NEWREGION; ENDPROTREGION; PROTREGION 7 3;", 3);

    const cgm::BeginProtectionRegion region = std::get<cgm::BeginProtectionRegion>(*input.reader->next());
    const cgm::Element next = *input.reader->next();
    const cgm::Element end = *input.reader->next();
    const cgm::ProtectionRegionIndicator indicator = std::get<cgm::ProtectionRegionIndicator>(*input.reader->next());

    CHECK(region.index == 7);
    CHECK(std::holds_alternative<cgm::NewRegion>(next));
    CHECK(std::holds_alternative<cgm::EndProtectionRegion>(end));
    CHECK(indicator.index == 7);
    CHECK(indicator.mode == cgm::ProtectionRegionMode::Shield);
}

TEST_CASE("A figure cannot nest inside a protection region", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x01\xa2\x00\x07\x01\x00"s : "BEGPROTREGION 7; BEGFIGURE;", 3);
    readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("A protection region round trips its line boundary", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = scopeWriter(output, encoding, 3);
    writer->beginPicture("p");
    writer->beginPictureBody();

    writer->beginProtectionRegion(9);
    writer->polyline({{1, 2}, {3, 4}});
    writer->endProtectionRegion();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    CHECK(std::get<cgm::BeginProtectionRegion>(*reader->next()).index == 9);
    CHECK(std::holds_alternative<cgm::IntegerPolyline>(*reader->next()));
    CHECK(std::holds_alternative<cgm::EndProtectionRegion>(*reader->next()));
}

TEST_CASE("Compound path readers restore the enclosing state", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const bool text = GENERATE(false, true);
    const std::string command = binary
        ? (text ? "\x02\x20"s : "\x01\xe0"s) + "\x40\x28\x00\x01\x00\x02\x00\x03\x00\x04"s
          + (text ? "\x02\x40"s : "\x02\x00"s) + "\x32\x42\x00\x01"s
        : (text ? "BEGCOMPOTEXTPATH;"s : "BEGCOMPOLINE;"s) + "LINE 1,2 3,4;"
          + (text ? "ENDCOMPOTEXTPATH;" : "ENDCOMPOLINE;") + "GENTEXTPATHMODE NONAXIS;";
    ScopeInput input(binary, command, 3);

    const cgm::Element begin = *input.reader->next();
    const cgm::Element line = *input.reader->next();
    const cgm::Element end = *input.reader->next();
    const cgm::GeneralizedTextPath path = std::get<cgm::GeneralizedTextPath>(*input.reader->next());

    CHECK(std::holds_alternative<cgm::BeginCompoundTextPath>(begin) == text);
    CHECK(std::holds_alternative<cgm::BeginCompoundLine>(begin) == !text);
    CHECK(std::holds_alternative<cgm::IntegerPolyline>(line));
    CHECK(std::holds_alternative<cgm::EndCompoundTextPath>(end) == text);
    CHECK(std::holds_alternative<cgm::EndCompoundLine>(end) == !text);
    CHECK(path.mode == cgm::GeneralizedTextPathMode::NonTangential);
}

TEST_CASE("Compound paths reject changes to line attributes", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x01\xe0\x50\x42\x00\x02"s : "BEGCOMPOLINE; LINETYPE 2;", 3);
    readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("A compound text path round trips before text resumes", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = scopeWriter(output, encoding, 3);
    writer->beginPicture("p");
    writer->beginPictureBody();

    writer->beginCompoundTextPath();
    writer->polyline({{1, 2}, {3, 4}});
    writer->endCompoundTextPath();
    writer->text({1, 2}, cgm::TextFlag::Final, "x");
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    CHECK(std::holds_alternative<cgm::BeginCompoundTextPath>(*reader->next()));
    CHECK(std::holds_alternative<cgm::IntegerPolyline>(*reader->next()));
    CHECK(std::holds_alternative<cgm::EndCompoundTextPath>(*reader->next()));
    CHECK(std::get<cgm::TextElement>(*reader->next()).text == "x");
}

TEST_CASE("Restoring a primitive context restores controls and retains operand modes", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x30\xc2\x00\x00\x30\xe2\x00\x01\x30\x61\x05\x00\x54\x82\xff\xfb\x31\x62\x00\x04"
          "\x30\xc2\x00\x01\x20\x42\x00\x01\x31\x82\x00\x04\x50\x83\x01\x02\x03\x00"s
        : "CLIP OFF; LINECLIPMODE SHAPE; AUXCOLR 5; PICKID -5; SAVEPRIMCONT 4;"
          "CLIP ON; COLRMODE DIRECT; RESPRIMCONT 4; LINECOLR 1 2 3;");
    readElements(*input.reader, 3);

    const cgm::PickIdentifier pick = std::get<cgm::PickIdentifier>(*input.reader->next());
    const cgm::SavePrimitiveContext save = std::get<cgm::SavePrimitiveContext>(*input.reader->next());
    readElements(*input.reader, 2);
    const cgm::RestorePrimitiveContext restore = std::get<cgm::RestorePrimitiveContext>(*input.reader->next());
    const cgm::ColorAttribute color = std::get<cgm::ColorAttribute>(*input.reader->next());

    CHECK(pick.name == -5);
    CHECK(save.name == 4);
    CHECK(restore.name == 4);
    CHECK_FALSE(restore.controls.clippingEnabled);
    CHECK(restore.controls.clippingModes.line == cgm::ClippingMode::Shape);
    REQUIRE(restore.controls.auxiliaryColor);
    CHECK(std::get<cgm::ColorIndex>(*restore.controls.auxiliaryColor).value == 5);
    CHECK(restore.controls.pickIdentifier == -5);
    CHECK(std::get<cgm::DirectColor>(color.value).blue == 3);
}

TEST_CASE("Restoring an unknown primitive context is malformed", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x31\x82\x00\x04"s : "RESPRIMCONT 4;");

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("A primitive context round trips at declared name precision", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = scopeWriter(output, encoding, 2);
    if (binary)
        writer->namePrecisionBinary(24);
    else
        writer->namePrecisionClearText(-90000, 90000);
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->savePrimitiveContext(-80000);
    writer->restorePrimitiveContext(-80000);
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 6);

    const cgm::SavePrimitiveContext save = std::get<cgm::SavePrimitiveContext>(*reader->next());
    const cgm::RestorePrimitiveContext restore = std::get<cgm::RestorePrimitiveContext>(*reader->next());

    CHECK(save.name == -80000);
    CHECK(restore.name == -80000);
}

TEST_CASE("Line cap events preserve endpoint and dash caps", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x54\xa4\x00\x03\x00\x02"s : "LINECAP 3,2;", 3);

    const cgm::StrokeCap cap = std::get<cgm::StrokeCap>(*input.reader->next());

    CHECK(cap.target == cgm::StrokeTarget::Line);
    CHECK(cap.cap == 3);
    CHECK(cap.dashCap == 2);
}

TEST_CASE("Stroke offsets cannot exceed one", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x55\x04\x00\x01\x80\x00"s : "LINETYPEINITOFFSET 1.5;", 3);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Line definitions preserve the active width mode and dash sequence", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x00\x62\x01p\x20\x62\x00\x00\x22\x28\xff\xf9\x00\x01\x00\x03\x00\x00"s
        : "BEGPIC 'p'; LINEWIDTHMODE ABS; LINEEDGETYPEDEF -7 1 3 0;", 3, false);
    readElements(*input.reader, 2);

    const cgm::LineAndEdgeTypeDefinition type = std::get<cgm::LineAndEdgeTypeDefinition>(*input.reader->next());

    CHECK(type.type == -7);
    CHECK(type.mode == cgm::SpecificationMode::Absolute);
    CHECK(std::get<std::int64_t>(type.repeatLength) == 1);
    CHECK(type.dashes == std::vector<std::int64_t>{3, 0});
}

TEST_CASE("Line definitions reject an empty dash sequence", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x00\x62\x01p\x22\x26\xff\xf9\x00\x01\x00\x00"s
        : "BEGPIC 'p'; LINEEDGETYPEDEF -7 1;", 3, false);
    readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Interior interpolation preserves its active size mode", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x22\x02\x00\x01\x55\x72\x00\x01\x00\x01\x00\x00\xff\xff\x00\x00\x00\x01\x00\x01\x00\x00\x02\x03"s
        : "INTSTYLEMODE SCALED; INTERPINT 1 1 -1 1 1 2 3;", 3);
    readElements(*input.reader, 1);

    const cgm::InterpolatedInterior interior = std::get<cgm::InterpolatedInterior>(*input.reader->next());

    CHECK(interior.mode == cgm::SpecificationMode::Scaled);
    CHECK(interior.style == cgm::InterpolationStyle::Parallel);
    REQUIRE(interior.geometry.size() == 2);
    REQUIRE(interior.stages.size() == 1);
    CHECK(interior.colors.size() == 2);
}

TEST_CASE("Triangular interiors reject a declared interpolation stage", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x55\x6c\x00\x03\xff\xfe\x00\x00\x00\x00\x00\x02\x00\x01"s
        : "INTERPINT 3 -2 0 0 2 1;", 3);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Hatch definitions retain both counted lists", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x00\x62\x01p\x22\x58\xff\xff\x00\x01\x00\x01\x00\x00\x00\x00\xff\xff"
          "\x00\x06\x00\x02\x00\x02\x00\x03\x00\x01\x00\x02"s
        : "BEGPIC 'p'; HATCHSTYLEDEF -1 CROSSHATCH 1 0 0 -1 6 2 2 3 1 2;", 3, false);
    readElements(*input.reader, 1);

    const cgm::HatchStyleDefinition style = std::get<cgm::HatchStyleDefinition>(*input.reader->next());

    CHECK(style.style == cgm::HatchStyle::Crosshatch);
    CHECK(std::get<std::int64_t>(style.directions[3]) == -1);
    CHECK(style.gaps == std::vector<std::int64_t>{2, 3});
    CHECK(style.lineTypes == std::vector<std::int64_t>{1, 2});
}

TEST_CASE("A geometric pattern cannot reference an undefined segment", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x00\x62\x01p\x22\x6c\x00\x07\xff\xfe\x00\x00\x00\x00\x00\x0a\x00\x0b"s
        : "BEGPIC 'p'; GEOPATDEF 7 -2 0,0 10,11;", 3, false);
    readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Text score events retain their type and flag pairs", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x55\x28\x00\x01\x00\x01\x00\x04\x00\x00"s
        : "TEXTSCORETYPE 1 ON 4 OFF;", 3);

    const cgm::TextScoreType scores = std::get<cgm::TextScoreType>(*input.reader->next());

    REQUIRE(scores.scores.size() == 2);
    CHECK(scores.scores[0].type == 1);
    CHECK(scores.scores[0].enabled);
    CHECK(scores.scores[1].type == 4);
    CHECK_FALSE(scores.scores[1].enabled);
}

TEST_CASE("Restricted text type requires version three", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x55\x42\x00\x06"s : "RESTRTEXTTYPE 6;");

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Structured data record decoding preserves nested fixed strings", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, "", 3);
    const std::string payload = binary
        ? "\x00\x06\x00\x02\x00\x08\xff\xfe\x00\x01\x00\x01\x0a\x00\x0e\x00\x01\x05glyph"s
        : "6 2 8 -2 1 1 '14 1 \"glyph\"'";

    const cgm::StructuredDataRecord record = input.reader->decodeStructuredDataRecord(payload);

    REQUIRE(record.members.size() == 2);
    CHECK(std::get<std::int64_t>(record.members[0].values[1]) == -2);
    const std::shared_ptr<const cgm::StructuredDataRecord> &child =
        std::get<std::shared_ptr<const cgm::StructuredDataRecord>>(record.members[1].values[0]);
    REQUIRE(child->members.size() == 1);
    CHECK(child->members[0].type == cgm::SdrType::FixedString);
    CHECK(std::get<std::string>(child->members[0].values[0]) == "glyph");
}

TEST_CASE("A structured data record rejects a truncated operand", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, "", 3);
    const std::string payload = binary ? "\x00\x06\x00\x01\x00"s : "6 1";

    CHECK_THROWS_AS(input.reader->decodeStructuredDataRecord(payload), cgm::ReadError);
}

TEST_CASE("Structured data record decoding bounds nested operands", "[scopes]")
{
    ScopeInput input(true, "", 3);
    std::string payload;
    for (int i = 0; i < 33; ++i)
        payload = "\x00\x01\x00\x01"s + static_cast<char>(payload.size()) + payload;

    CHECK_THROWS_AS(input.reader->decodeStructuredDataRecord(payload), cgm::ReadError);
}

TEST_CASE("CMYK selection changes the direct colour form in colour tables", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x12\x62\x00\x04\x00\x62\x01p\x00\x80\x54\x45\x01\x01\x02\x03\x04\x00"s
        : "COLRMODEL 4; BEGPIC 'p'; BEGPICBODY; COLRTABLE 1 1 2 3 4;", 3, false);

    CHECK(std::get<cgm::ColorModel>(*input.reader->next()) == cgm::ColorModel::CMYK);
    readElements(*input.reader, 2);
    const cgm::ColorTable table = std::get<cgm::ColorTable>(*input.reader->next());

    REQUIRE(table.colors.size() == 1);
    CHECK(table.colors.front().black == 4);
}

TEST_CASE("A CIELAB extent reads scale and offset pairs in component order", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x12\x62\x00\x02\x11\x58\x00\x01\x00\x00\xff\xfe\x00\x00\x00\x03\x00\x00"
          "\x00\x04\x00\x00\x00\x05\x00\x00\x00\x06\x00\x00"s
        : "COLRMODEL 2; COLRVALUEEXT 1 -2 3 4 5 6;", 3, false);
    readElements(*input.reader, 1);

    const cgm::ColorScaleOffsetExtent extent = std::get<cgm::ColorScaleOffsetExtent>(*input.reader->next());

    if (binary)
        CHECK(std::get<cgm::FixedPointReal>(extent.components[0].offset).whole == -2);
    else
        CHECK(std::get<double>(extent.components[0].offset) == -2);
}

TEST_CASE("CMYK rasters round trip their fourth component across a row", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = scopeWriter(output, encoding, 3);
    writer->colorModel(cgm::ColorModel::CMYK);
    writer->beginPicture("p");
    writer->colorSelectionMode(cgm::ColorMode::Direct);
    writer->beginPictureBody();
    writer->cellArray({0, 0}, {2, 1}, {2, 0},
        cgm::ColorGrid{2, 1, 0, {cgm::DirectColor{1, 2, 3, 4}, cgm::DirectColor{5, 6, 7, 8}}});
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 7);

    const cgm::CellArray array = std::get<cgm::CellArray>(*reader->next());

    REQUIRE(array.grid.cells.size() == 2);
    CHECK(std::get<cgm::DirectColor>(array.grid.cells[1]).black == 8);
}

TEST_CASE("CMYK calibration pairs grid component and coordinate lists", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    std::string zeros;
    for (int i = 0; i < 22; ++i)
        zeros += " 0";
    ScopeInput input(binary, binary
        ? "\x12\x62\x00\x04\x12\x9f\x00\x6a\x00\x09"s + std::string(86, '\0')
          + "\x00\x01\x01\x02\x03\x04\x00\x01\x00\x00\x00\x02\x00\x00\x00\x03\x00\x00"s
        : "COLRMODEL 4; COLRCALIB 9" + zeros + " 1 1 2 3 4 1 2 3;", 3, false);
    readElements(*input.reader, 1);

    const cgm::ColorCalibration calibration = std::get<cgm::ColorCalibration>(*input.reader->next());

    REQUIRE(calibration.gridLocations.size() == 1);
    CHECK(calibration.gridLocations.front().black == 4);
    REQUIRE(calibration.gridValues.size() == 1);
    CHECK(calibration.selection == cgm::ColorCalibrationSelection::WhiteAndGrid);
}

TEST_CASE("Colour calibration rejects a truncated lookup table", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    std::string zeros;
    for (int i = 0; i < 21; ++i)
        zeros += " 0";
    ScopeInput input(binary, binary ? "\x12\x9f\x00\x58\x00\x04"s + std::string(84, '\0') + "\x00\x01"s
        : "COLRCALIB 4" + zeros + " 1;", 3, false);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Font properties decode a fixed-string font family", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x12\xae\x00\x04\x00\x02\x09\x00\x0e\x00\x01\x04Sans"s
        : "FONTPROP 4 2 \"14 1 'Sans'\";", 3, false);

    const cgm::FontProperties properties = std::get<cgm::FontProperties>(*input.reader->next());

    REQUIRE(properties.values.size() == 1);
    REQUIRE(properties.values.front().value.members.size() == 1);
    const cgm::SdrMember &member = properties.values.front().value.members.front();
    CHECK(member.type == cgm::SdrType::FixedString);
    CHECK(std::get<std::string>(member.values.front()) == "Sans");
}

TEST_CASE("Glyph mapping preserves the code and glyph bases of a run", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x12\xda\x00\x02\x00\x00\x01" "B\x00\x02\x00\x01\x0f"
        "\x00\x12\x00\x03\x03\x01\x02\x00\x13\x00\x01\x00\x00\x01\x01"s
        : "GLYPHMAP 2 STD94 'B' 2 1 '18 2 3 258 19 1 257';", 3, false);

    const cgm::GlyphMapping mapping = std::get<cgm::GlyphMapping>(*input.reader->next());

    REQUIRE(mapping.runs.size() == 1);
    CHECK(mapping.runs.front().count == 3);
    CHECK(mapping.runs.front().firstCode == std::vector<std::uint8_t>{1, 2});
    CHECK(mapping.runs.front().firstGlyph == 257);
}

TEST_CASE("Picture directories preserve locations and leave sequential reading available", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x13\x08\x00\x01\x01p\x01\x02\x00\x00\x00\x62\x01p"s
        : "PICDIR UI16 'p' 258 0; BEGPIC 'p';", 4, false);

    const cgm::PictureDirectory directory = std::get<cgm::PictureDirectory>(*input.reader->next());

    CHECK(directory.unit == (binary ? cgm::DirectoryLocationUnit::Octets : cgm::DirectoryLocationUnit::Characters));
    CHECK(directory.type == cgm::DirectoryLocationType::Unsigned16);
    REQUIRE(directory.entries.size() == 1);
    CHECK(directory.entries.front().pictureLocation == 258);
    CHECK(directory.entries.front().applicationStructureDirectoryLocation == 0);
    CHECK(std::holds_alternative<cgm::BeginPicture>(*input.reader->next()));
}

TEST_CASE("Maximum VDC extents preserve corners without changing the picture extent", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x12\x28\xff\xff\xff\xfe\x00\x03\x00\x04"s
        : "MAXVDCEXT -1,-2 3,4;", 2, false);

    const cgm::MaximumVdcExtent extent = std::get<cgm::MaximumVdcExtent>(*input.reader->next());

    const cgm::IntegerVdcRectangle &corners = std::get<cgm::IntegerVdcRectangle>(extent.corners);
    CHECK(corners[0].x == -1);
    CHECK(corners[1].y == 4);
}

TEST_CASE("Scaled pattern vectors preserve their size mode and real operands", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x22\x02\x00\x01\x54\x30\x00\x01\x80\x00\xff\xff\x80\x00"
        "\x00\x02\x00\x00\x00\x00\x00\x00"s : "INTSTYLEMODE SCALED; PATSIZE 1.5 -0.5 2 0;", 3);
    readElements(*input.reader, 1);

    const cgm::PatternSize size = std::get<cgm::PatternSize>(*input.reader->next());

    CHECK(size.mode == cgm::SpecificationMode::Scaled);
    const cgm::RealVdcPoint &height = std::get<cgm::RealVdcPoint>(size.height);
    if (binary)
        CHECK(std::get<cgm::FixedPointReal>(height.y).whole == -1);
    else
        CHECK(std::get<double>(height.y) == -0.5);
}

TEST_CASE("Hyperbolic arcs retain the radius endpoints and ray vectors", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x42\xd4\x00\x00\x00\x00\x00\x02\x00\x00\x00\x00\x00\x01"
        "\x00\x01\x00\x00\x00\x03\x00\x01"s : "HYPERBARC 0,0 2,0 0,1 1 0 3 1;", 3);

    const cgm::HyperbolicArc arc = std::get<cgm::HyperbolicArc>(*input.reader->next());

    CHECK(std::get<cgm::Point<std::int64_t>>(arc.transverse).x == 2);
    CHECK(std::get<cgm::Point<std::int64_t>>(arc.conjugate).y == 1);
    CHECK(std::get<cgm::Point<std::int64_t>>(arc.endVector).x == 3);
}

TEST_CASE("Parabolic arcs have a tangent intersection and two endpoints", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x42\xec\x00\x00\x00\x00\x00\x01\x00\x00\x00\x00\x00\x01"s
        : "PARABARC 0,0 1,0 0,1;", 3);

    const cgm::ParabolicArc arc = std::get<cgm::ParabolicArc>(*input.reader->next());

    CHECK(std::get<cgm::Point<std::int64_t>>(arc.start).x == 1);
    CHECK(std::get<cgm::Point<std::int64_t>>(arc.end).y == 1);
}

TEST_CASE("Non-uniform spline decoding accepts the corrected end knot", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x43\x1f\x00\x24\x00\x02\x00\x02\x00\x00\x00\x00\x00\x01\x00\x01"s
            + std::string(8, '\0') + "\x00\x01\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00\x01\x00\x00"s
        : "NUB 2 2 0,0 1,1 0 0 1 1 0 1;", 3);

    const cgm::NonUniformBSpline spline = std::get<cgm::NonUniformBSpline>(*input.reader->next());

    CHECK(spline.curve.order == 2);
    CHECK(spline.curve.controlPoints.size() == 2);
    CHECK(spline.curve.knots.size() == 4);
}

TEST_CASE("Spline counts are checked against the remaining command", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x43\x24\x00\x02\x7f\xff"s : "NURB 2 32767;", 3);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Symbol library selections retain a declared reference", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x12\xe4\x01" "a\x01" "b\x00\x62\x01p\x00\x80\x56\x02\x00\x02"s
        : "SYMBOLLIBLIST 'a' 'b'; BEGPIC 'p'; BEGPICBODY; SYMBOLINDEX 2;", 3, false);
    const cgm::SymbolLibraries libraries = std::get<cgm::SymbolLibraries>(*input.reader->next());
    readElements(*input.reader, 2);

    const cgm::SymbolLibraryIndex selected = std::get<cgm::SymbolLibraryIndex>(*input.reader->next());

    CHECK(libraries.names == std::vector<std::string>{"a", "b"});
    CHECK(selected.index == 2);
}

TEST_CASE("Symbol orientation rejects collinear vectors", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x56\x68\x00\x01\x00\x02\x00\x02\x00\x04"s
        : "SYMBOlORI 1,2 2,4;", 3);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Symbol positions are decoded without resolving their content", "[scopes]")
{
    const int encoding = GENERATE(0, 1, 2);
    ScopeInput input(encoding == 0, encoding == 0
        ? "\x43\x6a\x00\x07\x00\x03\x00\x04\x00\x05\x00\x06"s
        : encoding == 1 ? "SYMBOL 7 3,4 5,6;" : "INCRSYMBOL 7 3,4 2,2;", 3);

    const cgm::PolySymbol symbol = std::get<cgm::PolySymbol>(*input.reader->next());

    CHECK(symbol.index == 7);
    const std::vector<cgm::Point<std::int64_t>> &positions =
        std::get<std::vector<cgm::Point<std::int64_t>>>(symbol.positions);
    REQUIRE(positions.size() == 2);
    CHECK(positions[1].x == 5);
    CHECK(positions[1].y == 6);
}

TEST_CASE("Tile array readers preserve the grid metadata", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x02\x7f\x00\x20\x00\x01\x00\x02\x00\x01\x00\x01\x00\x02\x00\x01\x00\x03\x00\x02"
          "\x00\x01\x00\x00\x00\x02\x00\x00\x00\x00\x00\x00\x00\x06\x00\x02\x02\x80"s
        : "BEGTILEARRAY 1,2 90 270 2 1 3 2 1 2 0 0 6 2; ENDTILEARRAY;", 3);

    const cgm::BeginTileArray begin = std::get<cgm::BeginTileArray>(*input.reader->next());

    CHECK(begin.definition.path.tiles == 2);
    CHECK(begin.definition.path.cellsPerTile == 3);
    CHECK(begin.definition.lineDirection == cgm::TileLineDirection::Degrees270);
    CHECK(readFailure(*input.reader).kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Tile bitmap values retain row padding and remove terminal alignment", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const std::string begin = binary
        ? "\x02\x7f\x00\x20\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x00\x01\x00\x03\x00\x01"
          "\x00\x01\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00\x03\x00\x01"s
        : "BEGTILEARRAY 0,0 0 90 1 1 3 1 1 1 0 0 3 1;";
    ScopeInput input(binary, begin + (binary ? "\x43\x89\x00\x05\x00\x04\x00\x01\x00\xa0\x00\x00\x02\x80"s
        : "BITONALTILE 5 4 0 1 '' A; ENDTILEARRAY;"), 3);
    readElements(*input.reader, 1);

    const cgm::BitonalTile tile = std::get<cgm::BitonalTile>(*input.reader->next());

    CHECK(tile.payload.cells.bitCount == 4);
    CHECK(tile.payload.cells.bytes == std::vector<std::uint8_t>{0xa0});
    CHECK(std::holds_alternative<cgm::EndTileArray>(*input.reader->next()));
}

TEST_CASE("Tile readers preserve opaque compressed data across encoding boundaries", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x02\x7f\x00\x20\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x00\x01\x00\x01\x00\x01"
          "\x00\x01\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00\x01\x00\x01"
          "\x43\x9f\x80\x08\x00\x02\x00\x00\x00\x01\x00\x12\x00\x03\x34\x56\x78\x00\x02\x80"s
        : "BEGTILEARRAY 0,0 0 90 1 1 1 1 1 1 0 0 1 1;"
          "BITONALTILE 2 0 0 1 '' 1234 5678; ENDTILEARRAY;", 3);
    readElements(*input.reader, 1);

    const cgm::BitonalTile tile = std::get<cgm::BitonalTile>(*input.reader->next());

    CHECK(tile.payload.cells.bitCount == 32);
    CHECK(tile.payload.cells.bytes == std::vector<std::uint8_t>{0x12, 0x34, 0x56, 0x78});
}

TEST_CASE("Application structures inside text return to the enclosing text continuation", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x40\x88\x00\x00\x00\x00\x00\x00\x01" "a\x02\xa6\x01s\x01t\x00\x00"
          "\x90\x26\x04role\x00\x02\xc0\x40\xc4\x00\x00\x01" "b\x02\xe0\x40\xc4\x00\x01\x01" "c"s
        : "TEXT 0,0 NOTFINAL 'a'; BEGAPS 's' 't' STLIST; APSATTR 'role' ''; BEGAPSBODY;"
          "APNDTEXT NOTFINAL 'b'; ENDAPS; APNDTEXT FINAL 'c';", 4);
    readElements(*input.reader, 1);

    CHECK(std::holds_alternative<cgm::BeginApplicationStructure>(*input.reader->next()));
    CHECK(std::get<cgm::ApplicationStructureAttribute>(*input.reader->next()).type == "role");
    CHECK(std::holds_alternative<cgm::BeginApplicationStructureBody>(*input.reader->next()));
    CHECK(std::get<cgm::AppendText>(*input.reader->next()).flag == cgm::TextFlag::NotFinal);
    CHECK(std::holds_alternative<cgm::EndApplicationStructure>(*input.reader->next()));
    CHECK(std::get<cgm::AppendText>(*input.reader->next()).flag == cgm::TextFlag::Final);
}

TEST_CASE("Application structure directories preserve locations without seeking", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x00\x62\x01p\x22\x85\x00\x00\x01s\xc8\x00\x00\x80"s
        : "BEGPIC 'p'; APSDIR UI8 's' 200; BEGPICBODY;", 4, false);
    readElements(*input.reader, 1);

    const cgm::ApplicationStructureDirectory value = std::get<cgm::ApplicationStructureDirectory>(*input.reader->next());

    REQUIRE(value.entries.size() == 1);
    CHECK(value.entries[0].identifier == "s");
    CHECK(value.entries[0].location == 200);
    CHECK(value.unit == (binary ? cgm::DirectoryLocationUnit::Octets : cgm::DirectoryLocationUnit::Characters));
    CHECK(std::holds_alternative<cgm::BeginPictureBody>(*input.reader->next()));
}

TEST_CASE("An explicit clear-text environment consumes the ISO 2022 return", "[scopes]")
{
    std::istringstream stream("\x1b%XBEGMF 'm'; MFVERSION 1; MFELEMLIST ''; ENDMF;\x1b%@tail");
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Iso2022ClearText{'X'});
    readElements(*reader, 3);

    const cgm::Element end = *reader->next();

    CHECK(std::holds_alternative<cgm::EndMetafile>(end));
    CHECK(stream.peek() == 't');
}

TEST_CASE("An incompatible ISO 2022 designation is reported as unsupported", "[scopes]")
{
    std::istringstream stream("\x1b%YBEGMF 'm';");
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Iso2022ClearText{'X'});

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Unsupported);
}

TEST_CASE("The complete binary Annex fixture preserves its polyline", "[scopes]")
{
    std::istringstream stream(cgm_test::binaryAnnexMetafile());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 5);

    const cgm::IntegerPolyline line = std::get<cgm::IntegerPolyline>(*reader->next());

    REQUIRE(line.points.size() == 4);
    CHECK(line.points.front().y == 2);
    CHECK(line.points[2].x == 2);
    CHECK(std::holds_alternative<cgm::EndPicture>(*reader->next()));
    CHECK(std::holds_alternative<cgm::EndMetafile>(*reader->next()));
    CHECK_FALSE(reader->next());
}

TEST_CASE("The complete Part Four example preserves its text continuation", "[scopes]")
{
    std::istringstream stream(
        "BEGMF 'metafile example'; MFVERSION 1; MFDESC '24 January 1984'; VDCTYPE REAL;"
        "INDEXPREC -127,127; MAXCOLRINDEX 7; MFELEMLIST 'DRAWINGPLUS';"
        "FONT_LIST 'Helvetica', 'Perpetua Bold', 'CGM_GENERIC: light italic';"
        "BEGMFDEFAULTS; VDCEXT 0,0,1,1; TEXT_FONT_INDEX 2; INT_STYLE SOLID; ENDMFDEFAULTS;"
        "% simple picture % BEGPIC 'PN 007'; MARKER_SIZE_MODE ABS; BEGPICBODY;"
        "LINE (0,0) (1,0) (1,1) (0,1) (0,0); ASF INTSTYLE INDIV; CIRCLE .5 .5 .3125;"
        "ASF MARKER_SIZE INDIV, MARKER_TYPE INDIV; MARKER_SIZE .005; MARKER_TYPE -3;"
        "MARKER .01 .01 .5 .5 % split marker list % .99 .99/"
        "CHAR_HEIGHT .04; TEXT_ALIGN CTR, BOTTOM, 0, 0;"
        "TEXT (.5,0) NOTFINAL \"PN 007 is a\";"
        "TEXT_FONT_INDEX 3; APND_TEXT NOTFINAL ' \"silly\" ';"
        "TEXT_FONT_INDEX 1; APND_TEXT FINAL 'example'; ENDPIC; ENDMF;");
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    std::string text;
    bool ended = false;

    while (const std::optional<cgm::Element> element = reader->next())
    {
        if (const cgm::TextElement *start = std::get_if<cgm::TextElement>(&*element))
            text = start->text;
        if (const cgm::AppendText *fragment = std::get_if<cgm::AppendText>(&*element))
            text += fragment->text;
        ended = std::holds_alternative<cgm::EndMetafile>(*element);
    }

    CHECK(text == "PN 007 is a \"silly\" example");
    CHECK(ended);
}

TEST_CASE("The ISO catalogue IDs round trip in an explicit element list", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    constexpr int maximumIds[]{23, 24, 20, 20, 29, 51, 1, 2, 7, 1};
    std::vector<cgm::ElementId> catalogue;
    for (int elementClass = 0; elementClass < 10; ++elementClass)
        for (int id = elementClass == 0 && binary ? 0 : 1; id <= maximumIds[elementClass]; ++id)
            if (!(elementClass == 0 && id >= 10 && id <= 12) && !(elementClass == 3 && id >= 13 && id <= 16))
                catalogue.push_back({elementClass, id});
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("catalogue");
    writer->metafileVersion(4);
    writer->metafileElementList(catalogue);
    writer->endMetafile();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 2);

    const cgm::MetafileElementList list = std::get<cgm::MetafileElementList>(*reader->next());

    REQUIRE(list.entries.size() == catalogue.size());
    for (std::size_t i = 0; i < catalogue.size(); ++i)
    {
        const cgm::ElementId read = std::get<cgm::ElementId>(list.entries[i]);
        CHECK(read.elementClass == catalogue[i].elementClass);
        CHECK(read.elementId == catalogue[i].elementId);
    }
}

TEST_CASE("Complete metafiles round trip representative versioned commands", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const int version = GENERATE(1, 2, 3, 4);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::vector<cgm::ElementId> elements{{4, 1}};
    if (version == 2)
        elements.insert(elements.end(), {{0, 8}, {0, 9}});
    if (version == 3)
        elements.push_back({4, 23});
    if (version == 4)
        elements.insert(elements.end(), {{0, 21}, {0, 22}, {0, 23}});
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(version);
    writer->metafileElementList(elements);
    writer->beginPicture("p");
    writer->beginPictureBody();
    switch (version)
    {
    case 2: writer->beginFigure(); break;
    case 3: writer->parabolicArc(cgm::Point<std::int64_t>{0, 0},
        cgm::Point<std::int64_t>{1, 0}, cgm::Point<std::int64_t>{0, 1}); break;
    case 4:
        writer->beginApplicationStructure("s", "shape", cgm::ApplicationInheritance::StateList);
        writer->beginApplicationStructureBody();
        break;
    }
    writer->polyline({{0, 0}, {1, 1}});
    if (version == 2)
        writer->endFigure();
    if (version == 4)
        writer->endApplicationStructure();
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::Element first = *reader->next();

    switch (version)
    {
    case 1: CHECK(std::holds_alternative<cgm::IntegerPolyline>(first)); break;
    case 2: CHECK(std::holds_alternative<cgm::BeginFigure>(first)); break;
    case 3: CHECK(std::holds_alternative<cgm::ParabolicArc>(first)); break;
    case 4: CHECK(std::holds_alternative<cgm::BeginApplicationStructure>(first)); break;
    }
    bool ended = false;
    while (const std::optional<cgm::Element> event = reader->next())
        ended = std::holds_alternative<cgm::EndMetafile>(*event);
    CHECK(ended);
}

namespace
{
std::string copyInApplication(bool binary, int placement, bool independent, bool nested)
{
    const std::string segment = binary ? "\x00\xc2\x00\x04\x00\xe0"s : "BEGSEG 4; ENDSEG;";
    const std::string picture = binary ? "\x00\x62\x01p"s : "BEGPIC 'p';";
    const std::string body = binary ? "\x00\x80"s : "BEGPICBODY;";
    std::string commands;
    if (placement == 0)
        commands += segment;
    commands += picture;
    if (placement == 1)
        commands += segment;
    commands += body;
    if (placement == 2)
        commands += segment;

    if (binary)
    {
        commands += "\x02\xa6\x01s\x01t\x00"s;
        commands += static_cast<char>(independent);
        commands += "\x02\xc0"s;
        if (nested)
            commands += "\x02\xa6\x01n\x01t\x00\x00\x02\xc0"s;
        commands += "\x80\x38\x00\x04\x00\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
            "\x00\x01\x00\x00\x00\x00\x00\x00\x00\x00"s;
    }
    else
    {
        commands += independent ? "BEGAPS 's' 't' APS;" : "BEGAPS 's' 't' STLIST;";
        commands += "BEGAPSBODY;";
        if (nested)
            commands += "BEGAPS 'n' 't' STLIST; BEGAPSBODY;";
        commands += "COPYSEG 4 1 0 0 1 0 0 NO;";
    }
    return commands;
}
}

TEST_CASE("The reader rejects a picture-body copy inside an independent structure", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const bool nested = GENERATE(false, true);
    ScopeInput input(binary, copyInApplication(binary, 2, true, nested), 4, false);
    readElements(*input.reader, nested ? 8 : 6);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
    REQUIRE(error.element);
    CHECK(error.element->elementClass == 8);
    CHECK(error.element->elementId == 1);
}

TEST_CASE("The reader accepts copies from segment placements visible in an application structure", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const int placement = GENERATE(0, 1, 2);
    ScopeInput input(binary, copyInApplication(binary, placement, placement != 2, false), 4, false);
    readElements(*input.reader, 6);

    const cgm::CopySegment copy = std::get<cgm::CopySegment>(*input.reader->next());

    CHECK(copy.name == 4);
}

namespace
{
std::string singleTileArray(bool binary)
{
    return binary
        ? "\x02\x7f\x00\x20\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x00\x01\x00\x01\x00\x01"
          "\x00\x01\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00\x01\x00\x01"s
        : "BEGTILEARRAY 0,0 0 90 1 1 1 1 1 1 0 0 1 1;";
}
}

TEST_CASE("Packed tile reads reject indexes above the maximum palette index", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const bool runs = GENERATE(false, true);
    const std::string descriptor = binary ? "\x11\x21\x02\x00"s : "MAXCOLRINDEX 2;";
    const std::string picture = binary ? binaryFirstPictureBody() : clearFirstPictureBody();
    const std::string tile = binary
        ? (runs ? "\x43\xaf\x00\x06\x00\x00\x00\x04\x06\x00\x06\x00\x01\x00\x01\x98\x00\x00"s
            : "\x43\xa9\x00\x05\x00\x00\x00\x04\x00\x30\x00\x00"s)
        : (runs ? "TILE 6 0 15 '6 1 1' 98;" : "TILE 5 0 15 '' 3;");
    ScopeInput input(binary, descriptor + picture + singleTileArray(binary) + tile, 3, false);
    readElements(*input.reader, 4);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
    REQUIRE(error.element);
    CHECK(error.element->elementClass == 4);
    CHECK(error.element->elementId == 29);
}

TEST_CASE("Packed clear-text tile reads reject components above the local limit", "[scopes]")
{
    const bool runs = GENERATE(false, true);
    const std::string picture = "BEGPIC 'p'; COLRMODE DIRECT; BEGPICBODY;";
    const std::string tile = runs ? "TILE 6 0 5 '6 1 1' 9C8;" : "TILE 5 0 5 '' 390;";
    ScopeInput input(false, picture + singleTileArray(false) + tile, 3, false);
    readElements(*input.reader, 4);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Registered tile compression is reported as unsupported", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const bool bitonal = GENERATE(false, true);
    const std::string tile = binary
        ? (bitonal ? "\x43\x89\x00\x07\x00\x00\x00\x01\x00\xde\xad\x00"s
            : "\x43\xa9\x00\x07\x00\x00\x00\x03\x00\xde\xad\x00"s)
        : (bitonal ? "BITONALTILE 7 0 0 1 '' DEAD;" : "TILE 7 0 3 '' DEAD;");
    ScopeInput input(binary, singleTileArray(binary) + tile, 3);
    readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Unsupported);
    REQUIRE(error.element);
    CHECK(error.element->elementClass == 4);
    CHECK(error.element->elementId == (bitonal ? 28 : 29));
}

TEST_CASE("Packed tile colours at the palette limit survive a round trip", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    const bool runs = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = scopeWriter(stream, encoding, 3);
    writer->maximumColorIndex(2);
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->beginTileArray(singleCellTileArray());
    const cgm::TileBitstream bits = runs ? cgm::TileBitstream{{0x90}, 5} : cgm::TileBitstream{{0x20}, 4};
    writer->tile({singleCellTilePayload(runs, bits), binary ? 4 : 15});
    writer->endTileArray();
    writer->endPicture();
    writer->endMetafile();
    std::istringstream input(stream.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(input, encoding);
    readElements(*reader, 7);

    const cgm::ColorTile tile = std::get<cgm::ColorTile>(*reader->next());

    CHECK(tile.payload.cells.bytes == bits.bytes);
    CHECK(tile.payload.cells.bitCount == bits.bitCount);
}
