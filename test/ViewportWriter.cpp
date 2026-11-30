#include "WriterFixture.h"

#include <catch2/catch.hpp>

using namespace std::string_literals;

TEST_CASE("Viewport corner operands follow the viewport mode and general precision", "[viewport]")
{
    const bool binary = GENERATE(false, true);
    const cgm::DeviceViewportMode mode = GENERATE(cgm::DeviceViewportMode::Fraction,
        cgm::DeviceViewportMode::Millimetres, cgm::DeviceViewportMode::PhysicalDeviceCoordinates);
    const bool fraction = mode == cgm::DeviceViewportMode::Fraction;
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->metafileVersion(2);
    writer->vdcType(fraction ? cgm::VdcType::Integer : cgm::VdcType::Real);
    if (binary)
    {
        writer->intPrecisionBinary(24);
        writer->realPrecisionBinary(cgm::RealPrecision::Fixed, 32, 32);
    }
    writer->deviceViewportSpecificationMode(mode, 0.5);
    output.str("");

    if (fraction)
        writer->deviceViewportReal({-0.25, 0.5}, {1.5, 2.0});
    else
        writer->deviceViewport({-5, 2}, {256, 4});

    if (binary)
        CHECK(output.str() == (fraction
            ? "\x21\x1f\x00\x20\xff\xff\xff\xff\xc0\x00\x00\x00\x00\x00\x00\x00\x80\x00\x00\x00"
              "\x00\x00\x00\x01\x80\x00\x00\x00\x00\x00\x00\x02\x00\x00\x00\x00"s
            : "\x21\x0c\xff\xff\xfb\x00\x00\x02\x00\x01\x00\x00\x00\x04"s));
    else
        CHECK(output.str() == (fraction ? "DevVP -0.25,0.5 1.5,2;\n" : "DevVP -5,2 256,4;\n"));
}

TEST_CASE("A binary viewport scale uses the last floating precision", "[viewport]")
{
    WriterFixture<cgm::Encoding::Binary> fixture;
    fixture.writer->metafileVersion(2);
    const bool previousFloating = GENERATE(false, true);
    if (previousFloating)
        fixture.writer->realPrecisionBinary(cgm::RealPrecision::Floating, 12, 52);
    fixture.writer->realPrecisionBinary(cgm::RealPrecision::Fixed, 32, 32);
    fixture.stream.str("");

    fixture.writer->deviceViewportSpecificationMode(cgm::DeviceViewportMode::Millimetres, 0.5);

    CHECK(fixture.stream.str() == (previousFloating
        ? "\x21\x2a\x00\x01\x3f\xe0\x00\x00\x00\x00\x00\x00"s
        : "\x21\x26\x00\x01\x3f\x00\x00\x00"s));
}

TEST_CASE("Viewport mapping encodes its three enumerations in order", "[viewport]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->metafileVersion(2);
    output.str("");

    writer->deviceViewportMapping(true, cgm::ViewportHorizontalAlignment::Right, cgm::ViewportVerticalAlignment::Center);

    CHECK(output.str() == (binary ? "\x21\x46\x00\x01\x00\x02\x00\x01"s : "DevVPMap Forced Right Ctr;\n"));
}

TEST_CASE("Viewport descriptors require version two or later", "[viewport]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);

    CHECK_THROWS_AS(writer->deviceViewportMapping(false, cgm::ViewportHorizontalAlignment::Left,
        cgm::ViewportVerticalAlignment::Bottom), std::logic_error);

    CHECK(output.str().empty());
}

TEST_CASE("Viewport defaults permit a later compatible version declaration", "[viewport]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("m");

    writer->metafileDefaultsReplacement([](cgm::MetafileWriter &defaults) {
        defaults.deviceViewportSpecificationMode(cgm::DeviceViewportMode::Millimetres, 0.5);
    });
    writer->metafileElementList(std::vector<cgm::ElementId>{});

    CHECK_THROWS_AS(writer->metafileVersion(1), std::invalid_argument);
    CHECK_NOTHROW(writer->metafileVersion(2));
}
