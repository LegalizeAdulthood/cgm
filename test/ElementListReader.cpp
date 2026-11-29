#include "ReaderFixture.h"

#include <sstream>

using namespace std::string_literals;

using cgm_test::binaryBegin;
using cgm_test::binaryEnd;
using cgm_test::clearBegin;
using cgm_test::clearEnd;
using cgm_test::readElements;
using cgm_test::readFailure;

TEST_CASE("Element list readers preserve the seven standard sets and explicit entries", "[reader][elements]")
{
    const bool binary = GENERATE(false, true);
    const bool listFirst = GENERATE(false, true);
    const auto fixture = GENERATE(table<cgm::MetafileElementSet, int, int, std::string>({
        {cgm::MetafileElementSet::Drawing, 1, 0, "drawing_set"},
        {cgm::MetafileElementSet::DrawingPlusControl, 1, 1, "drawingplus"},
        {cgm::MetafileElementSet::Version2, 2, 2, "version2"},
        {cgm::MetafileElementSet::ExtendedPrimitives, 2, 3, "extdprim"},
        {cgm::MetafileElementSet::Version2Gksm, 2, 4, "version2gksm"},
        {cgm::MetafileElementSet::Version3, 3, 5, "version3"},
        {cgm::MetafileElementSet::Version4, 4, 6, "version4"}
    }));
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string version = binary
        ? "\x10\x22\x00"s + static_cast<char>(std::get<1>(fixture))
        : "MFVERSION " + std::to_string(std::get<1>(fixture)) + ";";
    const std::string list = binary
        ? "\x11\x6a\x00\x02\xff\xff\x00"s + static_cast<char>(std::get<2>(fixture)) + "\x00\x04\x00\x01"s
        : "MFELEMLIST '" + std::get<3>(fixture) + ", LiNe';";
    std::istringstream stream((binary ? binaryBegin : clearBegin)
        + (listFirst ? list + version : version + list) + (binary ? binaryEnd : clearEnd));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 1);

    const cgm::Element first = reader->next().value();
    const cgm::Element second = reader->next().value();

    const cgm::MetafileElementList &contents = std::get<cgm::MetafileElementList>(listFirst ? first : second);
    REQUIRE(contents.entries.size() == 2);
    CHECK(std::get<cgm::MetafileElementSet>(contents.entries[0]) == std::get<0>(fixture));
    CHECK(std::get<cgm::ElementId>(contents.entries[1]).elementClass == 4);
    CHECK(std::get<cgm::ElementId>(contents.entries[1]).elementId == 1);
    REQUIRE(contents.elements.size() == 1);
    CHECK(contents.elements[0].elementId == 1);
    CHECK(std::holds_alternative<cgm::EndMetafile>(reader->next().value()));
}

TEST_CASE("Element list readers reject entries outside the declared metafile version", "[reader][elements]")
{
    const bool binary = GENERATE(false, true);
    const bool listFirst = GENERATE(false, true);
    const bool shorthand = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string list = binary
        ? (shorthand ? "\x11\x66\x00\x01\xff\xff\x00\x06"s : "\x11\x66\x00\x01\x00\x09\x00\x01"s)
        : (shorthand ? "MFELEMLIST 'VERSION4';"s : "MFELEMLIST 'APSATTR';"s);
    const std::string version = binary ? "\x10\x22\x00\x03"s : "MFVERSION 3;"s;
    std::istringstream stream((binary ? binaryBegin : clearBegin) + (listFirst ? list + version : version + list));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 2);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Binary element lists honor the active count and signed index widths", "[reader][elements]")
{
    std::istringstream stream(binaryBegin + "\x10\x82\x00\x08\x10\xc1\x08\x00\x10\x21\x01\x00"
        "\x11\x65\x02\xff\x01\x00\x00\x00"s);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 4);

    const cgm::Element element = reader->next().value();

    const cgm::MetafileElementList &list = std::get<cgm::MetafileElementList>(element);
    REQUIRE(list.entries.size() == 2);
    CHECK(std::get<cgm::MetafileElementSet>(list.entries[0]) == cgm::MetafileElementSet::DrawingPlusControl);
    REQUIRE(list.elements.size() == 1);
    CHECK(list.elements[0].elementClass == 0);
    CHECK(list.elements[0].elementId == 0);
}

TEST_CASE("Element list readers reject unknown or unrepresentable entries", "[reader][elements]")
{
    const auto fixture = GENERATE(table<cgm::Encoding, std::string, cgm::ReadErrorKind>({
        {cgm::Encoding::Binary, "\x11\x66\x00\x01\xff\xff\x00\x07"s, cgm::ReadErrorKind::Malformed},
        {cgm::Encoding::Binary, "\x11\x66\x00\x02\x00\x04\x00\x01"s, cgm::ReadErrorKind::Malformed},
        {cgm::Encoding::Binary, "\x11\x66\x00\x01\x00\x00\x00\x0a"s, cgm::ReadErrorKind::Malformed},
        {cgm::Encoding::ClearText, "MFELEMLIST 'NOOP';", cgm::ReadErrorKind::Unsupported},
        {cgm::Encoding::ClearText, "MFELEMLIST 'DRAWINGSET,,LINE';", cgm::ReadErrorKind::Malformed}
    }));
    const cgm::Encoding encoding = std::get<0>(fixture);
    std::istringstream stream((encoding == cgm::Encoding::Binary ? binaryBegin : clearBegin) + std::get<1>(fixture));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 1);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == std::get<2>(fixture));
}

TEST_CASE("Mixed metafile element lists round trip in both encodings", "[reader][elements]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream bytes;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(bytes, encoding);
    writer->beginMetafile("m");
    writer->metafileElementListEntries({cgm::ElementId{9, 1}, cgm::MetafileElementSet::Version4, cgm::ElementId{8, 7}});
    writer->metafileVersion(4);
    writer->endMetafile();
    std::istringstream stream(bytes.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 1);

    const cgm::Element element = reader->next().value();
    const cgm::Element version = reader->next().value();

    const cgm::MetafileElementList &list = std::get<cgm::MetafileElementList>(element);
    REQUIRE(list.entries.size() == 3);
    CHECK(std::get<cgm::ElementId>(list.entries[0]).elementClass == 9);
    CHECK(std::get<cgm::MetafileElementSet>(list.entries[1]) == cgm::MetafileElementSet::Version4);
    CHECK(std::get<cgm::ElementId>(list.entries[2]).elementId == 7);
    CHECK(std::get<cgm::MetafileVersion>(version).version == 4);
    CHECK(std::holds_alternative<cgm::EndMetafile>(reader->next().value()));
}
