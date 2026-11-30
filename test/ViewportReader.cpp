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
