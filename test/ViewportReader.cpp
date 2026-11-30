#include "ReaderFixture.h"

#include <sstream>

using namespace cgm_test;

namespace
{
struct PictureDescriptorInput
{
    PictureDescriptorInput(cgm::Encoding encoding, const std::string &commands,
        const std::string &metadata = {}, int metadataCount = 0, int version = 2)
        : stream(document(encoding, commands, metadata, version)), reader(cgm::createReader(stream, encoding))
    {
        readElements(*reader, 4 + metadataCount);
    }

    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader;

private:
    static std::string document(cgm::Encoding encoding, const std::string &commands,
        const std::string &metadata, int version)
    {
        if (encoding == cgm::Encoding::Binary)
        {
            std::string descriptor = binaryMinimalDescriptor();
            descriptor[7] = static_cast<char>(version);
            return descriptor + metadata + "\x00\x62\x01p"s + commands;
        }
        return "BEGMF ''; MFVERSION " + std::to_string(version) + "; MFELEMLIST '';"
            + metadata + "BEGPIC 'p';" + commands;
    }
};
}

TEST_CASE("Integer viewport coordinates use integer precision with real VDC active", "[viewport]")
{
    const bool binary = GENERATE(false, true);
    const bool metric = GENERATE(false, true);
    const std::string mode = binary
        ? "\x21\x26\x00"s + static_cast<char>(metric ? 1 : 2) + "\x3f\x00\x00\x00"s
        : (metric ? "DEVVPMODE MM .5;"s : "DEVVPMODE PHYDEVCOORD .5;"s);
    const std::string corners = binary ? "\x21\x0c\xff\xff\xfb\x00\x00\x02\x00\x01\x00\x00\x00\x04"s
        : "DEVVP (-5,2) (256,4);";
    PictureDescriptorInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, mode + corners,
        binary ? "\x10\x62\x00\x01\x10\x82\x00\x18"s : "VDCTYPE REAL;", binary ? 2 : 1);
    readElements(*input.reader, 1);

    const cgm::DeviceViewport viewport = std::get<cgm::DeviceViewport>(*input.reader->next());

    CHECK(viewport.mode == (metric ? cgm::DeviceViewportMode::Millimetres : cgm::DeviceViewportMode::PhysicalDeviceCoordinates));
    const cgm::IntegerViewportCorners points = std::get<cgm::IntegerViewportCorners>(viewport.corners);
    CHECK(points[0].x == -5);
    CHECK(points[1].x == 256);
    CHECK(points[1].y == 4);
}

TEST_CASE("Fractional viewport coordinates use general real precision", "[viewport]")
{
    const bool binary = GENERATE(false, true);
    const std::string command = binary
        ? "\x21\x1f\x00\x20\xff\xff\xff\xff\xc0\x00\x00\x00\x00\x00\x00\x00\x80\x00\x00\x00"
          "\x00\x00\x00\x01\x80\x00\x00\x00\x00\x00\x00\x02\x00\x00\x00\x00"s
        : "DEVVP -.25,.5 1.5,2;";
    PictureDescriptorInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, command,
        binary ? "\x10\xa6\x00\x01\x00\x20\x00\x20"s : "", binary ? 1 : 0);

    const cgm::DeviceViewport viewport = std::get<cgm::DeviceViewport>(*input.reader->next());

    CHECK(viewport.mode == cgm::DeviceViewportMode::Fraction);
    const cgm::RealViewportCorners points = std::get<cgm::RealViewportCorners>(viewport.corners);
    if (binary)
    {
        const cgm::FixedPointReal firstX = std::get<cgm::FixedPointReal>(points[0].x);
        CHECK(firstX.whole == -1);
        CHECK(firstX.fraction == 0xc0000000);
        CHECK(std::get<cgm::FixedPointReal>(points[1].y).whole == 2);
    }
    else
    {
        CHECK(std::get<double>(points[0].x) == -0.25);
        CHECK(std::get<double>(points[1].y) == 2.0);
    }
}

TEST_CASE("A viewport scale retains the last floating precision after a fixed declaration", "[viewport]")
{
    PictureDescriptorInput input(cgm::Encoding::Binary,
        "\x21\x2a\x00\x01\x3f\xf0\x00\x00\x00\x00\x00\x01"s,
        "\x10\xa6\x00\x00\x00\x0c\x00\x34\x10\xa6\x00\x01\x00\x10\x00\x10"s, 2);

    const cgm::DeviceViewportSpecification specification = std::get<cgm::DeviceViewportSpecification>(*input.reader->next());

    CHECK(specification.mode == cgm::DeviceViewportMode::Millimetres);
    CHECK(specification.scaleFactor == 1.0000000000000002);
}

TEST_CASE("Viewport mapping retains all three values", "[viewport]")
{
    const bool binary = GENERATE(false, true);
    PictureDescriptorInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText,
        binary ? "\x21\x46\x00\x01\x00\x02\x00\x01"s : "DEVVPMAP FORCED RIGHT CTR;");

    const cgm::DeviceViewportMapping mapping = std::get<cgm::DeviceViewportMapping>(*input.reader->next());

    CHECK(mapping.forceIsotropic);
    CHECK(mapping.horizontal == cgm::ViewportHorizontalAlignment::Right);
    CHECK(mapping.vertical == cgm::ViewportVerticalAlignment::Center);
}

TEST_CASE("A viewport mode in metafile defaults is inherited by each picture", "[viewport]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("");
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    writer->metafileDefaultsReplacement([](cgm::MetafileWriter &defaults) {
        defaults.deviceViewportSpecificationMode(cgm::DeviceViewportMode::Millimetres, 0.25);
    });
    writer->metafileVersion(2);
    writer->beginPicture("p");
    writer->deviceViewport({2, 3}, {5, 8});
    writer->beginPictureBody();
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::DeviceViewport viewport = std::get<cgm::DeviceViewport>(*reader->next());

    CHECK(viewport.mode == cgm::DeviceViewportMode::Millimetres);
    CHECK(std::get<cgm::IntegerViewportCorners>(viewport.corners)[1].y == 8);
}

namespace
{
struct BundleExpectation
{
    std::size_t kind;
    bool absolute;
    bool direct;
    bool binary;
};

void checkBundle(const cgm::AttributeSize &size, const cgm::ColorValue &color,
    std::int64_t index, std::int64_t type, const BundleExpectation &expected)
{
    const cgm::SizeAttribute attributes[] = {cgm::SizeAttribute::LineWidth, cgm::SizeAttribute::MarkerSize,
        cgm::SizeAttribute::EdgeWidth};
    CHECK(index == 513);
    CHECK(type == -3);
    CHECK(size.attribute == attributes[expected.kind]);
    CHECK(size.mode == (expected.absolute ? cgm::SpecificationMode::Absolute : cgm::SpecificationMode::Scaled));
    if (expected.absolute)
        CHECK(std::get<std::int64_t>(size.value) == 7);
    else if (expected.binary)
    {
        const cgm::FixedPointReal value = std::get<cgm::FixedPointReal>(size.value);
        CHECK(value.whole == 1);
        CHECK(value.fraction == 0x80000000);
    }
    else
        CHECK(std::get<double>(size.value) == 1.5);
    if (expected.direct)
    {
        const cgm::DirectColor value = std::get<cgm::DirectColor>(color);
        CHECK(value.red == 10);
        CHECK(value.green == 20);
        CHECK(value.blue == 30);
    }
    else
        CHECK(std::get<cgm::ColorIndex>(color).value == 6);
}
}

TEST_CASE("Bundle readers retain the active size and colour modes at definition", "[bundles]")
{
    const std::size_t kind = GENERATE(0, 1, 2);
    const bool absolute = GENERATE(false, true);
    const bool direct = GENERATE(false, true);
    const bool binary = GENERATE(false, true);
    const char *const modeCommands[] = {"LINEWIDTHMODE ABS;", "MARKERSIZEMODE ABS;", "EDGEWIDTHMODE ABS;"};
    const unsigned int modeCodes[] = {0x62, 0x82, 0xa2};
    const char *const representationNames[] = {"LINEREP", "MARKERREP", "EDGEREP"};
    const unsigned int representationCodes[] = {0x60, 0x80, 0xe0};
    std::string commands;
    if (binary)
    {
        if (absolute)
            commands += "\x20"s + static_cast<char>(modeCodes[kind]) + "\x00\x00"s;
        if (direct)
            commands += "\x20\x42\x00\x01"s;
        const std::string operands = "\x00\x02\x01\xff\xff\xfd"s
            + (absolute ? "\x00\x07"s : "\x00\x01\x80\x00"s)
            + (direct ? "\x0a\x14\x1e"s : "\x06"s);
        commands += "\x21"s + static_cast<char>(representationCodes[kind] + operands.size()) + operands + "\x00"s;
    }
    else
    {
        if (absolute)
            commands += modeCommands[kind];
        if (direct)
            commands += "COLRMODE DIRECT;";
        commands += std::string(representationNames[kind]) + (absolute ? " 513, -3, 7, " : " 513, -3, 1.5, ")
            + (direct ? "10, 20, 30;" : "6;");
    }
    PictureDescriptorInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, commands,
        binary ? "\x10\xc2\x00\x18"s : "", binary ? 1 : 0);
    readElements(*input.reader, absolute + direct);

    const cgm::Element event = *input.reader->next();

    const BundleExpectation expected{kind, absolute, direct, binary};
    if (kind == 0)
    {
        const cgm::LineRepresentation &bundle = std::get<cgm::LineRepresentation>(event);
        checkBundle(bundle.width, bundle.color, bundle.index, bundle.type, expected);
    }
    else if (kind == 1)
    {
        const cgm::MarkerRepresentation &bundle = std::get<cgm::MarkerRepresentation>(event);
        checkBundle(bundle.size, bundle.color, bundle.index, bundle.type, expected);
    }
    else
    {
        const cgm::EdgeRepresentation &bundle = std::get<cgm::EdgeRepresentation>(event);
        checkBundle(bundle.width, bundle.color, bundle.index, bundle.type, expected);
    }
}

TEST_CASE("Bundle readers reject version one and picture body placement", "[bundles]")
{
    const bool binary = GENERATE(false, true);
    const bool body = GENERATE(false, true);
    const std::string command = binary
        ? (body ? "\x00\x80"s : ""s) + "\x21\x69\x00\x02\x00\x01\x00\x01\x00\x00\x03\x00"s
        : (body ? "BEGPICBODY;"s : ""s) + "LINEREP 2 1 1 3;";
    PictureDescriptorInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, command, {}, 0, body ? 2 : 1);
    if (body)
        readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("An edge bundle round trips through metafile defaults", "[bundles]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(2);
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    writer->metafileDefaultsReplacement([](cgm::MetafileWriter &defaults) {
        defaults.edgeWidthSpecificationMode(cgm::SpecificationMode::Absolute);
        defaults.edgeRepresentation(4, -2, 8, cgm::ColorIndex{3});
    });
    writer->endMetafile();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 3);

    const cgm::MetafileDefaultsReplacement defaults = std::get<cgm::MetafileDefaultsReplacement>(*reader->next());

    REQUIRE(defaults.payload->elements.size() == 2);
    const cgm::EdgeRepresentation &bundle = std::get<cgm::EdgeRepresentation>(defaults.payload->elements[1]);
    CHECK(bundle.width.mode == cgm::SpecificationMode::Absolute);
    CHECK(std::get<std::int64_t>(bundle.width.value) == 8);
    CHECK(bundle.type == -2);
    CHECK(std::get<cgm::ColorIndex>(bundle.color).value == 3);
}

TEST_CASE("Absolute real bundle dimensions are independent of general real precision", "[bundles]")
{
    const bool binary = GENERATE(false, true);
    PictureDescriptorInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText,
        binary ? "\x20\xa2\x00\x00\x21\xe9\x00\x02\x00\x01\x00\x00\x80\x00\x03\x00"s
            : "EDGEWIDTHMODE ABS; EDGEREP 2 1 .5 3;",
        binary ? "\x10\x62\x00\x01\x10\xa6\x00\x00\x00\x0c\x00\x34"s : "VDCTYPE REAL;", binary ? 2 : 1);
    readElements(*input.reader, 1);

    const cgm::EdgeRepresentation bundle = std::get<cgm::EdgeRepresentation>(*input.reader->next());

    CHECK(bundle.width.mode == cgm::SpecificationMode::Absolute);
    if (binary)
        CHECK(std::get<cgm::FixedPointReal>(bundle.width.value).fraction == 0x80000000);
    else
        CHECK(std::get<double>(bundle.width.value) == 0.5);
}

TEST_CASE("Text bundle readers retain font precision and both general real values", "[bundles]")
{
    const bool binary = GENERATE(false, true);
    PictureDescriptorInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, binary
        ? "\x21\xaf\x00\x07\x00\x09\x00\x02\x00\x01\x80\x00\xff\xff\xc0\x00\x05\x00"s
        : "TEXTREP 7,9,STROKE,1.5,-.25,5;");

    const cgm::TextRepresentation bundle = std::get<cgm::TextRepresentation>(*input.reader->next());

    CHECK(bundle.index == 7);
    CHECK(bundle.fontIndex == 9);
    CHECK(bundle.precision == cgm::TextPrecision::Stroke);
    if (binary)
    {
        const cgm::FixedPointReal expansion = std::get<cgm::FixedPointReal>(bundle.expansion);
        const cgm::FixedPointReal spacing = std::get<cgm::FixedPointReal>(bundle.spacing);
        CHECK(expansion.whole == 1);
        CHECK(expansion.fraction == 0x80000000);
        CHECK(spacing.whole == -1);
        CHECK(spacing.fraction == 0xc0000000);
    }
    else
    {
        CHECK(std::get<double>(bundle.expansion) == 1.5);
        CHECK(std::get<double>(bundle.spacing) == -0.25);
    }
    CHECK(std::get<cgm::ColorIndex>(bundle.color).value == 5);
}

TEST_CASE("Fill bundles retain direct colour and both trailing indices", "[bundles]")
{
    const bool binary = GENERATE(false, true);
    PictureDescriptorInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, binary
        ? "\x20\x42\x00\x01\x21\xcb\x00\x03\x00\x02\x04\x05\x06\xff\xf9\x00\x08\x00"s
        : "COLRMODE DIRECT; FILLREP 3 PAT 4,5,6 -7 8;");
    readElements(*input.reader, 1);

    const cgm::FillRepresentation bundle = std::get<cgm::FillRepresentation>(*input.reader->next());

    CHECK(bundle.index == 3);
    CHECK(bundle.style == cgm::InteriorStyle::Pattern);
    const cgm::DirectColor color = std::get<cgm::DirectColor>(bundle.color);
    CHECK(color.red == 4);
    CHECK(color.green == 5);
    CHECK(color.blue == 6);
    CHECK(bundle.hatchIndex == -7);
    CHECK(bundle.patternIndex == 8);
}

TEST_CASE("A fill bundle round trips in the metafile defaults", "[bundles]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(2);
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    writer->metafileDefaultsReplacement([](cgm::MetafileWriter &defaults) {
        defaults.fillRepresentation(2, cgm::InteriorStyle::Solid, cgm::ColorIndex{3}, 4, 5);
    });
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 3);

    const cgm::MetafileDefaultsReplacement value = std::get<cgm::MetafileDefaultsReplacement>(*reader->next());

    REQUIRE(value.payload->elements.size() == 1);
    const cgm::FillRepresentation bundle = std::get<cgm::FillRepresentation>(value.payload->elements[0]);
    CHECK(bundle.style == cgm::InteriorStyle::Solid);
    CHECK(bundle.hatchIndex == 4);
    CHECK(bundle.patternIndex == 5);
}

TEST_CASE("A text bundle is invalid in the picture body", "[bundles]")
{
    const bool binary = GENERATE(false, true);
    PictureDescriptorInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, binary
        ? "\x00\x80\x21\xaf\x00\x07\x00\x09\x00\x02\x00\x01\x80\x00\xff\xff\xc0\x00\x05\x00"s
        : "BEGPICBODY; TEXTREP 7 9 STROKE 1.5 -.25 5;");
    readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}
