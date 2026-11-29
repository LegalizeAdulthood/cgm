#include <cgm/builder.h>

#include <catch2/catch.hpp>
#include <sstream>

TEST_CASE("The fluent writer forwards picture descriptors and scopes", "[builder]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const std::vector<cgm::ElementId> elements{{1, 12}, {2, 1}, {2, 2}, {2, 3}, {2, 4}, {2, 6}, {2, 7}, {5, 3}};
    const std::function<void(cgm::MetafileWriter &)> defaults = [](cgm::MetafileWriter &writer) {
        writer.lineWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    };
    std::ostringstream expected;
    const std::unique_ptr<cgm::MetafileWriter> direct = cgm::create(expected, encoding);
    direct->beginMetafile("m");
    direct->metafileVersion(1);
    direct->metafileElementList(elements);
    direct->metafileDefaultsReplacement(defaults);
    direct->beginPicture("picture");
    direct->scalingMode(cgm::ScalingMode::Metric, 2.5f);
    direct->colorSelectionMode(cgm::ColorMode::Direct);
    direct->lineWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    direct->markerSizeSpecificationMode(cgm::SpecificationMode::Scaled);
    direct->vdcExtent(10, 20, 1, 2);
    direct->backgroundColor(14, 21, 35);
    direct->beginPictureBody();
    direct->lineWidth(9.0f);
    direct->endPicture();
    direct->endMetafile();
    std::ostringstream actual;

    cgm::Builder(cgm::create(actual, encoding)).begin("m").version(1).elementList(elements)
        .defaultsReplacement(defaults).beginPicture("picture")
        .scaleMode(cgm::ScalingMode::Metric, 2.5f).colorMode(cgm::ColorMode::Direct)
        .lineWidthMode(cgm::SpecificationMode::Absolute).markerSizeMode(cgm::SpecificationMode::Scaled)
        .vdcExtent(10, 20, 1, 2).backgroundColor(14, 21, 35).beginPictureBody()
        .lineWidth(9.0f).endPicture().endMetafile();

    CHECK(actual.str() == expected.str());
}

TEST_CASE("The fluent writer can close a binary metafile without a picture", "[builder]")
{
    using namespace std::string_literals;
    std::ostringstream output;

    cgm::Builder(cgm::create(output, cgm::Encoding::Binary)).begin("m").version(1)
        .indexPrecisionBinary(24).elementList({}).endMetafile();

    CHECK(output.str() == "\x00\x22\x01m\x10\x22\x00\x01\x10\xc2\x00\x18\x11\x62\x00\x00\x00\x40"s);
}
