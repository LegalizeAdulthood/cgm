#include "WriterFixture.h"

#include <catch2/catch.hpp>
#include <tuple>

using namespace std::string_literals;

TEST_CASE("Fill reference points use the active VDC type", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool real = GENERATE(false, true);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    if (real)
        writer->vdcType(cgm::VdcType::Real);
    output.str("");

    if (real)
        writer->fillReferencePointReal({0.25, 0.5});
    else
        writer->fillReferencePoint({-2, 3});

    if (encoding == cgm::Encoding::Binary)
        CHECK(output.str() == (real ? "\x53\xe8\x00\x00\x40\x00\x00\x00\x80\x00"s : "\x53\xe4\xff\xfe\x00\x03"s));
    else
        CHECK(output.str() == (real ? "FillRefPt 0.25,0.5;\n" : "FillRefPt -2,3;\n"));
}

TEST_CASE("Pattern size writes the height vector before the width vector", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool real = GENERATE(false, true);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    if (real)
        writer->vdcType(cgm::VdcType::Real);
    output.str("");

    if (real)
        writer->patternSizeReal({0.25, 0.5}, {0.75, 1.0});
    else
        writer->patternSize({-2, 3}, {4, -5});

    if (encoding == cgm::Encoding::Binary)
    {
        CHECK(output.str() == (real
            ? "\x54\x30\x00\x00\x40\x00\x00\x00\x80\x00\x00\x00\xc0\x00\x00\x01\x00\x00"s
            : "\x54\x28\xff\xfe\x00\x03\x00\x04\xff\xfb"s));
    }
    else
        CHECK(output.str() == (real ? "PatSize 0.25,0.5 0.75,1;\n" : "PatSize -2,3 4,-5;\n"));
}

TEST_CASE("Bundle indices use the binary index precision", "[attributes]")
{
    using Method = void (cgm::MetafileWriter::*)(int);
    const std::tuple<Method, std::string, std::string> sample = GENERATE(
        table<Method, std::string, std::string>({
            {&cgm::MetafileWriter::lineBundleIndex, "\x50\x24"s, "LineIndex"},
            {&cgm::MetafileWriter::markerBundleIndex, "\x50\xa4"s, "MarkerIndex"},
            {&cgm::MetafileWriter::textBundleIndex, "\x51\x24"s, "TextIndex"},
            {&cgm::MetafileWriter::fillBundleIndex, "\x52\xa4"s, "FillIndex"},
            {&cgm::MetafileWriter::edgeBundleIndex, "\x53\x44"s, "EdgeIndex"}}));
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const Method method = std::get<0>(sample);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    if (encoding == cgm::Encoding::Binary)
        writer->indexPrecisionBinary(32);
    output.str("");

    (writer.get()->*method)(513);

    if (encoding == cgm::Encoding::Binary)
        CHECK(output.str() == std::get<1>(sample) + "\x00\x00\x02\x01"s);
    else
        CHECK(output.str() == std::get<2>(sample) + " 513;\n");
}

TEST_CASE("Edge type retains private negative index values", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    if (encoding == cgm::Encoding::Binary)
        writer->indexPrecisionBinary(24);
    output.str("");

    writer->edgeType(-2);

    CHECK(output.str() == (encoding == cgm::Encoding::Binary
        ? "\x53\x63\xff\xff\xfe\x00"s : "EdgeType -2;\n"));
}

TEST_CASE("Edge colour uses the selected colour mode", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool direct = GENERATE(false, true);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    if (direct)
        writer->colorSelectionMode(cgm::ColorMode::Direct);
    output.str("");

    writer->edgeColor(direct ? cgm::ColorValue{cgm::DirectColor{10, 20, 30}} : cgm::ColorValue{cgm::ColorIndex{6}});

    if (encoding == cgm::Encoding::Binary)
        CHECK(output.str() == (direct ? "\x53\xa3\x0a\x14\x1e\x00"s : "\x53\xa1\x06\x00"s));
    else
        CHECK(output.str() == (direct ? "EdgeColr 10 20 30;\n" : "EdgeColr 6;\n"));
}

TEST_CASE("Edge visibility emits the on or off enumeration", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool enabled = GENERATE(false, true);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);

    writer->edgeVisibility(enabled);

    if (encoding == cgm::Encoding::Binary)
        CHECK(output.str() == (enabled ? "\x53\xc2\x00\x01"s : "\x53\xc2\x00\x00"s));
    else
        CHECK(output.str() == (enabled ? "EdgeVis On;\n" : "EdgeVis Off;\n"));
}

TEST_CASE("Aspect source flags write ordered identifier and source pairs", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    const std::vector<cgm::AspectSourceFlag> flags{
        {cgm::Aspect::EdgeColor, cgm::AspectSource::Bundled},
        {cgm::Aspect::LineType, cgm::AspectSource::Individual}};

    writer->aspectSourceFlags(flags);

    CHECK(output.str() == (encoding == cgm::Encoding::Binary
        ? "\x54\x68\x00\x11\x00\x01\x00\x00\x00\x00"s : "ASF EdgeColr Bundled LineType Indiv;\n"));
}

TEST_CASE("Aspect source flags validate every pair before emitting", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool invalidAspect = GENERATE(false, true);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    const std::vector<cgm::AspectSourceFlag> flags{
        {cgm::Aspect::LineType, cgm::AspectSource::Individual},
        {invalidAspect ? static_cast<cgm::Aspect>(18) : cgm::Aspect::MarkerType,
            invalidAspect ? cgm::AspectSource::Bundled : static_cast<cgm::AspectSource>(2)}};

    CHECK_THROWS_AS(writer->aspectSourceFlags(flags), std::invalid_argument);

    CHECK(output.str().empty());
}

TEST_CASE("Character set declarations encode typed string-fixed pairs", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    const std::vector<cgm::CharacterSetDesignator> sets{
        {cgm::CharacterSetType::Standard94, "B"}, {cgm::CharacterSetType::Standard96, "A"}};

    writer->characterSetList(sets);

    CHECK(output.str() == (encoding == cgm::Encoding::Binary
        ? "\x11\xc8\x00\x00\x01" "B" "\x00\x01\x01" "A"s
        : "CharSetList Std94 \"B\", Std96 \"A\";\n"));
}

TEST_CASE("Character set selections use the declared index precision", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool alternate = GENERATE(false, true);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    if (encoding == cgm::Encoding::Binary)
        writer->indexPrecisionBinary(24);
    output.str("");

    if (alternate)
        writer->alternateCharacterSetIndex(2);
    else
        writer->characterSetIndex(2);

    if (encoding == cgm::Encoding::Binary)
        CHECK(output.str() == (alternate ? "\x52\x83\x00\x00\x02\x00"s : "\x52\x63\x00\x00\x02\x00"s));
    else
        CHECK(output.str() == (alternate ? "AltCharSetIndex 2;\n" : "CharSetIndex 2;\n"));
}

TEST_CASE("Font lists retain the full lengths and quoting of font names", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    const std::string longName = std::string(80, 'F') + "\"Q";

    writer->fontList({longName, "R"});

    if (encoding == cgm::Encoding::Binary)
        CHECK(output.str() == "\x11\xbf\x00\x55\x52"s + longName + "\x01R\x00"s);
    else
        CHECK(output.str() == "FontList \"" + std::string(80, 'F') + "\"\"Q\", \"R\";\n");
}

TEST_CASE("Character coding announces each supported technique", "[attributes]")
{
    using Coding = cgm::CharCodeAnnouncer;
    const std::tuple<Coding, std::string, std::string> sample = GENERATE(table<Coding, std::string, std::string>({
        {Coding::Basic7Bit, "\x00\x00"s, "Basic7Bit"}, {Coding::Basic8Bit, "\x00\x01"s, "Basic8Bit"},
        {Coding::Extended7Bit, "\x00\x02"s, "Extd7Bit"}, {Coding::Extended8Bit, "\x00\x03"s, "Extd8Bit"}}));
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);

    writer->characterCodingAnnouncer(std::get<0>(sample));

    CHECK(output.str() == (encoding == cgm::Encoding::Binary
        ? "\x11\xe2"s + std::get<1>(sample) : "CharCoding " + std::get<2>(sample) + ";\n"));
}
