#include "ReaderFixture.h"
#include "WriterFixture.h"

#include <sstream>
#include <tuple>

using namespace cgm_test;

namespace
{
void checkReal(const cgm::RealOperand &actual, const cgm::RealOperand &expected)
{
    if (const cgm::FixedPointReal *fixed = std::get_if<cgm::FixedPointReal>(&expected))
    {
        const cgm::FixedPointReal value = std::get<cgm::FixedPointReal>(actual);
        CHECK(value.whole == fixed->whole);
        CHECK(value.fraction == fixed->fraction);
    }
    else
        CHECK(std::get<double>(actual) == std::get<double>(expected));
}

cgm::RealOperand expectedQuarter(bool binary, unsigned int numerator)
{
    if (!binary)
        return numerator / 4.0;
    return cgm::FixedPointReal{static_cast<std::int32_t>(numerator / 4), (numerator % 4) << 30};
}

class AttributeInput
{
public:
    AttributeInput(cgm::Encoding encoding, std::string body, std::string descriptor = {},
        std::string picture = {}, int descriptorCount = 0, int pictureCount = 0)
        : stream(document(encoding, std::move(body), descriptor, picture)),
          reader(cgm::createReader(stream, encoding))
    {
        readElements(*reader, 5 + descriptorCount + pictureCount);
    }

    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader;

private:
    static std::string document(cgm::Encoding encoding, std::string body,
        const std::string &descriptor, const std::string &picture)
    {
        if (encoding == cgm::Encoding::Binary)
            return binaryMinimalDescriptor() + descriptor + "\x00\x62\x01p"s + picture + "\x00\x80"s + body;
        return clearMinimalDescriptor() + descriptor + "BEGPIC 'p';" + picture + "BEGPICBODY;" + body;
    }
};
}

TEST_CASE("Fill reference points read a single VDC point", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    AttributeInput input(encoding, binary ? "\x53\xe4\xff\xfe\x00\x03"s : "FILLREFPT (-2,3);");

    const cgm::FillReferencePoint reference = std::get<cgm::FillReferencePoint>(*input.reader->next());

    const cgm::Point<std::int64_t> point = std::get<cgm::Point<std::int64_t>>(reference.point);
    CHECK(point.x == -2);
    CHECK(point.y == 3);
}

TEST_CASE("Pattern size reads signed components in height and width order", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    AttributeInput input(encoding, binary ? "\x54\x28\xff\xfe\x00\x03\x00\x04\xff\xfb"s : "PATSIZE -2 3 4 -5;");

    const cgm::PatternSize size = std::get<cgm::PatternSize>(*input.reader->next());

    CHECK(std::get<cgm::Point<std::int64_t>>(size.height).x == -2);
    CHECK(std::get<cgm::Point<std::int64_t>>(size.height).y == 3);
    CHECK(std::get<cgm::Point<std::int64_t>>(size.width).x == 4);
    CHECK(std::get<cgm::Point<std::int64_t>>(size.width).y == -5);
}

TEST_CASE("Real fill geometry round trips with real VDC operands", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->vdcType(cgm::VdcType::Real);
    const std::string descriptor = output.str();
    output.str("");
    writer->fillReferencePointReal({0.125, 0.25});
    writer->patternSizeReal({0.25, 0.5}, {0.75, 1.0});
    AttributeInput input(encoding, output.str(), descriptor, {}, 1);

    const cgm::FillReferencePoint reference = std::get<cgm::FillReferencePoint>(*input.reader->next());
    const cgm::PatternSize size = std::get<cgm::PatternSize>(*input.reader->next());

    const cgm::RealOperand eighth = binary ? cgm::RealOperand{cgm::FixedPointReal{0, 0x20000000}} : cgm::RealOperand{0.125};
    checkReal(std::get<cgm::RealVdcPoint>(reference.point).x, eighth);
    checkReal(std::get<cgm::RealVdcPoint>(reference.point).y, expectedQuarter(binary, 1));
    checkReal(std::get<cgm::RealVdcPoint>(size.height).x, expectedQuarter(binary, 1));
    checkReal(std::get<cgm::RealVdcPoint>(size.height).y, expectedQuarter(binary, 2));
    checkReal(std::get<cgm::RealVdcPoint>(size.width).x, expectedQuarter(binary, 3));
    checkReal(std::get<cgm::RealVdcPoint>(size.width).y, expectedQuarter(binary, 4));
}

TEST_CASE("Bundle indices read the declared index width", "[attributes]")
{
    using Kind = cgm::BundleKind;
    const std::tuple<Kind, std::string, std::string> sample = GENERATE(table<Kind, std::string, std::string>({
        {Kind::Line, "\x50\x23"s, "LINEINDEX"}, {Kind::Marker, "\x50\xa3"s, "MARKERINDEX"},
        {Kind::Text, "\x51\x23"s, "TEXTINDEX"}, {Kind::Fill, "\x52\xa3"s, "FILLINDEX"},
        {Kind::Edge, "\x53\x43"s, "EDGEINDEX"}}));
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    AttributeInput input(encoding, binary ? std::get<1>(sample) + "\x00\x02\x01\x00"s
        : std::get<2>(sample) + " 513;", binary ? "\x10\xc2\x00\x18"s : "", {}, binary ? 1 : 0);

    const cgm::BundleIndex bundle = std::get<cgm::BundleIndex>(*input.reader->next());

    CHECK(bundle.kind == std::get<0>(sample));
    CHECK(bundle.index == 513);
}

TEST_CASE("Primitive type indices retain negative private values", "[attributes]")
{
    using Kind = cgm::TypeAttributeKind;
    const std::tuple<Kind, std::string, std::string> sample = GENERATE(table<Kind, std::string, std::string>({
        {Kind::Line, "\x50\x42"s, "LINETYPE"}, {Kind::Marker, "\x50\xc2"s, "MARKERTYPE"},
        {Kind::Edge, "\x53\x62"s, "EDGETYPE"}}));
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    AttributeInput input(encoding, binary ? std::get<1>(sample) + "\xff\xfd"s : std::get<2>(sample) + " -3;");

    const cgm::TypeAttribute type = std::get<cgm::TypeAttribute>(*input.reader->next());

    CHECK(type.kind == std::get<0>(sample));
    CHECK(type.value == -3);
}

TEST_CASE("Edge colour reads the selected colour mode", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool direct = GENERATE(false, true);
    const bool binary = encoding == cgm::Encoding::Binary;
    const std::string command = binary ? (direct ? "\x53\xa3\x0a\x14\x1e\x00"s : "\x53\xa1\x06\x00"s)
        : (direct ? "EDGECOLR 10 20 30;" : "EDGECOLR 6;");
    const std::string mode = direct ? (binary ? "\x20\x42\x00\x01"s : "COLRMODE DIRECT;") : "";
    AttributeInput input(encoding, command, {}, mode, 0, direct ? 1 : 0);

    const cgm::ColorAttribute attribute = std::get<cgm::ColorAttribute>(*input.reader->next());

    CHECK(attribute.kind == cgm::ColorAttributeKind::Edge);
    if (direct)
    {
        const cgm::DirectColor rgb = std::get<cgm::DirectColor>(attribute.value);
        CHECK(rgb.red == 10);
        CHECK(rgb.green == 20);
        CHECK(rgb.blue == 30);
    }
    else
        CHECK(std::get<cgm::ColorIndex>(attribute.value).value == 6);
}

TEST_CASE("Edge visibility round trips in both encodings", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool enabled = GENERATE(false, true);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->edgeVisibility(enabled);
    AttributeInput input(encoding, output.str());

    const cgm::EdgeVisibility visibility = std::get<cgm::EdgeVisibility>(*input.reader->next());

    CHECK(visibility.enabled == enabled);
}

TEST_CASE("Aspect source flags read ordered aspect and source pairs", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    AttributeInput input(encoding, encoding == cgm::Encoding::Binary
        ? "\x54\x68\x00\x11\x00\x01\x00\x00\x00\x00"s : "ASF EDGECOLR BUNDLED, LINETYPE INDIV;");

    const cgm::AspectSourceFlags values = std::get<cgm::AspectSourceFlags>(*input.reader->next());

    REQUIRE(values.flags.size() == 2);
    CHECK(values.flags[0].aspect == cgm::Aspect::EdgeColor);
    CHECK(values.flags[0].source == cgm::AspectSource::Bundled);
    CHECK(values.flags[1].aspect == cgm::Aspect::LineType);
    CHECK(values.flags[1].source == cgm::AspectSource::Individual);
}

TEST_CASE("Clear-text pseudo-aspects expand in order", "[attributes]")
{
    AttributeInput input(cgm::Encoding::ClearText, "ASF ALLLINE BUNDLED LINETYPE INDIV;");

    const cgm::AspectSourceFlags values = std::get<cgm::AspectSourceFlags>(*input.reader->next());

    REQUIRE(values.flags.size() == 4);
    CHECK(values.flags[0].aspect == cgm::Aspect::LineType);
    CHECK(values.flags[1].aspect == cgm::Aspect::LineWidth);
    CHECK(values.flags[2].aspect == cgm::Aspect::LineColor);
    CHECK(values.flags[2].source == cgm::AspectSource::Bundled);
    CHECK(values.flags[3].aspect == cgm::Aspect::LineType);
    CHECK(values.flags[3].source == cgm::AspectSource::Individual);
}

TEST_CASE("Aspect source flags reject an incomplete pair", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    AttributeInput input(encoding, encoding == cgm::Encoding::Binary ? "\x54\x62\x00\x11"s : "ASF EDGECOLR;");

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Basic fill attributes decode their style and index operands", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    AttributeInput input(encoding, encoding == cgm::Encoding::Binary
        ? "\x52\xc2\x00\x02\x53\x02\xff\xfd\x53\x22\x00\x05"s
        : "INTSTYLE PAT; HATCHINDEX -3; PATINDEX 5;");

    const cgm::InteriorStyle style = std::get<cgm::InteriorStyle>(*input.reader->next());
    const cgm::HatchIndexAttribute hatch = std::get<cgm::HatchIndexAttribute>(*input.reader->next());
    const cgm::PatternIndexAttribute pattern = std::get<cgm::PatternIndexAttribute>(*input.reader->next());

    CHECK(style == cgm::InteriorStyle::Pattern);
    CHECK(hatch.index == -3);
    CHECK(pattern.index == 5);
}

TEST_CASE("Aspect source flags round trip a bundle choice", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->aspectSourceFlags({{cgm::Aspect::FillColor, cgm::AspectSource::Bundled}});
    AttributeInput input(encoding, output.str());

    const cgm::AspectSourceFlags values = std::get<cgm::AspectSourceFlags>(*input.reader->next());

    REQUIRE(values.flags.size() == 1);
    CHECK(values.flags.front().aspect == cgm::Aspect::FillColor);
    CHECK(values.flags.front().source == cgm::AspectSource::Bundled);
}

namespace
{
struct DescriptorInput
{
    DescriptorInput(cgm::Encoding encoding, const std::string &descriptor)
        : stream((encoding == cgm::Encoding::Binary ? binaryMinimalDescriptor() : clearMinimalDescriptor()) + descriptor),
          reader(cgm::createReader(stream, encoding))
    {
        readElements(*reader, 3);
    }

    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader;
};
}

TEST_CASE("Font lists read repeated names as string-fixed values", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    DescriptorInput input(encoding, binary ? "\x11\xa6\x03" "A\"B" "\x01" "R"s
        : "FONTLIST 'A\"B', 'R';");

    const cgm::FontListDescriptor list = std::get<cgm::FontListDescriptor>(*input.reader->next());

    CHECK(list.names == std::vector<std::string>{"A\"B", "R"});
}

TEST_CASE("Character set lists read repeated typed designations", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    DescriptorInput input(encoding, binary ? "\x11\xc8\x00\x00\x01" "B" "\x00\x01\x01" "A"s
        : "CHARSETLIST STD94'B', STD96, 'A';");

    const cgm::CharacterSetList list = std::get<cgm::CharacterSetList>(*input.reader->next());

    REQUIRE(list.sets.size() == 2);
    CHECK(list.sets[0].type == cgm::CharacterSetType::Standard94);
    CHECK(list.sets[0].designation == "B");
    CHECK(list.sets[1].type == cgm::CharacterSetType::Standard96);
    CHECK(list.sets[1].designation == "A");
}

TEST_CASE("Character coding reads the announced technique", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    DescriptorInput input(encoding, binary ? "\x11\xe2\x00\x03"s
        : "CHARCODING EXTD8BIT;");

    const cgm::CharCodeAnnouncer coding = std::get<cgm::CharCodeAnnouncer>(*input.reader->next());

    CHECK(coding == cgm::CharCodeAnnouncer::Extended8Bit);
}

TEST_CASE("Text font index reads a font reference", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    AttributeInput input(encoding, encoding == cgm::Encoding::Binary ? "\x51\x42\x00\x02"s : "TEXTFONTINDEX 2;");

    const cgm::TextFontIndex index = std::get<cgm::TextFontIndex>(*input.reader->next());

    CHECK(index.index == 2);
}

TEST_CASE("Character set references round trip with the selected role", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool alternate = GENERATE(false, true);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->characterSetList({{cgm::CharacterSetType::Standard94, "B"}, {cgm::CharacterSetType::Standard96, "A"}});
    const std::string descriptor = output.str();
    output.str("");
    if (alternate)
        writer->alternateCharacterSetIndex(2);
    else
        writer->characterSetIndex(1);
    AttributeInput input(encoding, output.str(), descriptor, {}, 1);

    const cgm::CharacterSetIndex index = std::get<cgm::CharacterSetIndex>(*input.reader->next());

    CHECK(index.alternate == alternate);
    CHECK(index.index == (alternate ? 2 : 1));
}

TEST_CASE("Text precision reads a text rendering mode", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    AttributeInput input(encoding, encoding == cgm::Encoding::Binary ? "\x51\x62\x00\x01"s : "TEXTPREC CHAR;");

    const cgm::TextPrecision precision = std::get<cgm::TextPrecision>(*input.reader->next());

    CHECK(precision == cgm::TextPrecision::Character);
}

TEST_CASE("Text path reads the direction of writing", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    AttributeInput input(encoding, encoding == cgm::Encoding::Binary ? "\x52\x22\x00\x03"s : "TEXTPATH DOWN;");

    const cgm::TextPath path = std::get<cgm::TextPath>(*input.reader->next());

    CHECK(path == cgm::TextPath::Down);
}

TEST_CASE("Binary expansion uses the general real precision", "[attributes]")
{
    using Case = std::tuple<std::string, std::string, cgm::RealOperand>;
    const Case sample = GENERATE(values<Case>({
        {"\x10\xa6\x00\x01\x00\x10\x00\x10"s, "\x51\x84\x00\x01\x40\x00"s, cgm::FixedPointReal{1, 0x40000000}},
        {"\x10\xa6\x00\x01\x00\x20\x00\x20"s, "\x51\x88\x00\x00\x00\x01\x00\x00\x00\x01"s, cgm::FixedPointReal{1, 1}},
        {"\x10\xa6\x00\x00\x00\x09\x00\x17"s, "\x51\x84\x3f\xa0\x00\x00"s, 1.25},
        {"\x10\xa6\x00\x00\x00\x0c\x00\x34"s, "\x51\x88\x3f\xf0\x00\x00\x00\x00\x00\x01"s, 0x1.0000000000001p0}}));
    AttributeInput input(cgm::Encoding::Binary, std::get<1>(sample), std::get<0>(sample), {}, 1);

    const cgm::CharacterExpansion expansion = std::get<cgm::CharacterExpansion>(*input.reader->next());

    checkReal(expansion.factor, std::get<2>(sample));
}

TEST_CASE("Character spacing retains a negative real", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    AttributeInput input(encoding, binary ? "\x51\xa4\xff\xff\x80\x00"s : "CHARSPACE -.5;");

    const cgm::CharacterSpacing spacing = std::get<cgm::CharacterSpacing>(*input.reader->next());

    const cgm::RealOperand expected = binary ? cgm::RealOperand{cgm::FixedPointReal{-1, 0x80000000}} : cgm::RealOperand{-0.5};
    checkReal(spacing.spacing, expected);
}

TEST_CASE("Text alignment reads both continuous operands", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    AttributeInput input(encoding, binary
        ? "\x52\x4c\x00\x04\x00\x06\x00\x00\x40\x00\x00\x00\xc0\x00"s
        : "TEXTALIGN CONTHORIZ, CONTVERT, .25, .75;");

    const cgm::TextAlignment alignment = std::get<cgm::TextAlignment>(*input.reader->next());

    CHECK(alignment.horizontal == cgm::HorizAlign::Continuous);
    CHECK(alignment.vertical == cgm::VertAlign::Continuous);
    checkReal(alignment.continuousHorizontal, expectedQuarter(binary, 1));
    checkReal(alignment.continuousVertical, expectedQuarter(binary, 3));
}

TEST_CASE("Text attributes reject nonfinite real operands", "[attributes]")
{
    using Case = std::tuple<cgm::Encoding, std::string, std::string>;
    const Case sample = GENERATE(values<Case>({
        {cgm::Encoding::ClearText, {}, "CHAREXPAN NaN;"},
        {cgm::Encoding::Binary, "\x10\xa6\x00\x00\x00\x09\x00\x17"s, "\x51\x84\x7f\x80\x00\x00"s},
        {cgm::Encoding::Binary, "\x10\xa6\x00\x00\x00\x0c\x00\x34"s, "\x51\xa8\x7f\xf8\x00\x00\x00\x00\x00\x00"s}}));
    AttributeInput input(std::get<0>(sample), std::get<2>(sample), std::get<1>(sample), {}, std::get<1>(sample).empty() ? 0 : 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Binary text alignment preserves both exact 32.32 offsets on round trip", "[attributes]")
{
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, cgm::Encoding::Binary);
    writer->realPrecisionBinary(cgm::RealPrecision::Fixed, 32, 32);
    const std::string descriptor = output.str();
    output.str("");
    writer->textAlignment(cgm::HorizAlign::Continuous, cgm::VertAlign::Continuous,
        cgm::FixedPointReal{0, 7}, cgm::FixedPointReal{0, 11});
    AttributeInput input(cgm::Encoding::Binary, output.str(), descriptor, {}, 1);

    const cgm::TextAlignment alignment = std::get<cgm::TextAlignment>(*input.reader->next());

    checkReal(alignment.continuousHorizontal, cgm::FixedPointReal{0, 7});
    checkReal(alignment.continuousVertical, cgm::FixedPointReal{0, 11});
}
