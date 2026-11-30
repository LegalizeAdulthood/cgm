#include "WriterFixture.h"

#include <catch2/catch.hpp>
#include <tuple>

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

TEST_CASE("Bundle representations encode index type size and colour in order", "[bundles]")
{
    using Setter = void (cgm::MetafileWriter::*)(cgm::SpecificationMode);
    using Emit = void (cgm::MetafileWriter::*)(int, int, const cgm::BundleSize &, const cgm::ColorValue &);
    const std::tuple<Setter, Emit, int, std::string> sample = GENERATE(table<Setter, Emit, int, std::string>({
        {&cgm::MetafileWriter::lineWidthSpecificationMode, &cgm::MetafileWriter::lineRepresentation, 0x60, "LineRep"},
        {&cgm::MetafileWriter::markerSizeSpecificationMode, &cgm::MetafileWriter::markerRepresentation, 0x80, "MarkerRep"},
        {&cgm::MetafileWriter::edgeWidthSpecificationMode, &cgm::MetafileWriter::edgeRepresentation, 0xe0, "EdgeRep"}}));
    const cgm::SpecificationMode mode = GENERATE(cgm::SpecificationMode::Absolute, cgm::SpecificationMode::Scaled,
        cgm::SpecificationMode::Fractional, cgm::SpecificationMode::Millimetres);
    const bool binary = GENERATE(false, true);
    const bool direct = GENERATE(false, true);
    const bool absolute = mode == cgm::SpecificationMode::Absolute;
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->metafileVersion(3);
    if (binary)
        writer->indexPrecisionBinary(24);
    (writer.get()->*std::get<0>(sample))(mode);
    writer->colorSelectionMode(direct ? cgm::ColorMode::Direct : cgm::ColorMode::Indexed);
    output.str("");
    const cgm::BundleSize size = absolute ? cgm::BundleSize{7} : cgm::BundleSize{1.5};
    const cgm::ColorValue color = direct ? cgm::ColorValue{cgm::DirectColor{10, 20, 30}} : cgm::ColorValue{cgm::ColorIndex{6}};

    (writer.get()->*std::get<1>(sample))(513, -3, size, color);

    if (binary)
    {
        const std::string operands = "\x00\x02\x01\xff\xff\xfd"s
            + (absolute ? "\x00\x07"s : "\x00\x01\x80\x00"s)
            + (direct ? "\x0a\x14\x1e"s : "\x06"s);
        CHECK(output.str() == "\x21"s + static_cast<char>(std::get<2>(sample) + operands.size()) + operands + "\x00"s);
    }
    else
        CHECK(output.str() == std::get<3>(sample) + (absolute ? " 513 -3 7" : " 513 -3 1.5")
            + (direct ? " 10 20 30;\n" : " 6;\n"));
}

TEST_CASE("Bundle representations require a version two picture descriptor", "[bundles]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool inBody = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(inBody ? 2 : 1);
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    writer->beginPicture("p");
    if (inBody)
        writer->beginPictureBody();
    output.str("");

    CHECK_THROWS_AS(writer->lineRepresentation(2, 1, 1.0, cgm::ColorIndex{2}), std::logic_error);

    CHECK(output.str().empty());
}

TEST_CASE("Bundle size fields support exact fixed-point operands", "[bundles]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->metafileVersion(2);
    if (binary)
        writer->realPrecisionBinary(cgm::RealPrecision::Fixed, 32, 32);
    output.str("");

    writer->edgeRepresentation(2, 1, cgm::FixedPointReal{1, 1}, cgm::ColorIndex{3});

    CHECK(output.str() == (binary
        ? "\x21\xed\x00\x02\x00\x01\x00\x00\x00\x01\x00\x00\x00\x01\x03\x00"s
        : "EdgeRep 2 1 1.00000000023283064365386962890625 3;\n"));
}

TEST_CASE("An absolute real bundle size uses VDC precision", "[bundles]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->metafileVersion(2);
    writer->vdcType(cgm::VdcType::Real);
    writer->edgeWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    if (binary)
        writer->realPrecisionBinary(cgm::RealPrecision::Floating, 12, 52);
    output.str("");

    writer->edgeRepresentation(2, 1, 0.5, cgm::ColorIndex{3});

    CHECK(output.str() == (binary ? "\x21\xe9\x00\x02\x00\x01\x00\x00\x80\x00\x03\x00"s
        : "EdgeRep 2 1 0.5 3;\n"));
}

TEST_CASE("Text representations preserve general real and font operands in order", "[bundles]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output,
        binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->metafileVersion(2);
    output.str("");

    writer->textRepresentation(7, 9, cgm::TextPrecision::Stroke, 1.5, -0.25, cgm::ColorIndex{5});

    CHECK(output.str() == (binary
        ? "\x21\xaf\x00\x07\x00\x09\x00\x02\x00\x01\x80\x00\xff\xff\xc0\x00\x05\x00"s
        : "TextRep 7 9 Stroke 1.5 -0.25 5;\n"));
}

TEST_CASE("Fill representations place direct colour before the hatch and pattern indices", "[bundles]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output,
        binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->metafileVersion(2);
    writer->colorSelectionMode(cgm::ColorMode::Direct);
    output.str("");

    writer->fillRepresentation(3, cgm::InteriorStyle::Pattern, cgm::DirectColor{4, 5, 6}, -7, 8);

    CHECK(output.str() == (binary
        ? "\x21\xcb\x00\x03\x00\x02\x04\x05\x06\xff\xf9\x00\x08\x00"s
        : "FillRep 3 Pat 4 5 6 -7 8;\n"));
}
