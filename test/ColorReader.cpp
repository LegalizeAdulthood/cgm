#include "ReaderFixture.h"

#include <sstream>

using namespace std::string_literals;
using cgm_test::binaryBegin;
using cgm_test::clearBegin;
using cgm_test::readElements;
using cgm_test::readFailure;

TEST_CASE("Colour readers keep unsigned RGB components and index limits", "[reader][color]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string commands = binary
        ? binaryBegin + "\x10\x22\x00\x02\x11\x62\x00\x00\x10\xe2\x00\x20\x11\x02\x00\x20"
          "\x11\x24\xff\xff\xff\xff\x11\x58\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
          "\x80\x00\x00\x00\x00\x00\x00\x02\xff\xff\xff\xff\x00\x62\x01p"
          "\x20\xec\x80\x00\x00\x00\x00\x00\x00\x02\xff\xff\xff\xff"
          "\x00\x80\x50\x84\xff\xff\xff\xff\x20\x42\x00\x01"
          "\x50\x8c\x80\x00\x00\x00\x00\x00\x00\x02\xff\xff\xff\xff"s
        : clearBegin + "MFVERSION 2; MFELEMLIST ''; COLRPREC 4294967295; COLRINDEXPREC 4294967295;"
          "MAXCOLRINDEX 4294967295; COLRVALUEEXT 0 0 0 2147483648 2 4294967295;"
          "BEGPIC 'p'; BACKCOLR 2147483648 2 4294967295; BEGPICBODY;"
          "LINECOLR 4294967295; COLRMODE DIRECT; LINECOLR 2147483648 2 4294967295;";
    std::istringstream stream(commands);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 3);

    const cgm::Element precision = reader->next().value();
    const cgm::Element indexPrecision = reader->next().value();
    const cgm::Element maximum = reader->next().value();
    const cgm::Element extent = reader->next().value();
    readElements(*reader, 1);
    const cgm::Element background = reader->next().value();
    readElements(*reader, 1);
    const cgm::Element indexed = reader->next().value();
    const cgm::Element mode = reader->next().value();
    const cgm::Element direct = reader->next().value();

    if (binary)
    {
        CHECK(std::get<cgm::BinaryIntegerPrecision>(std::get<cgm::ColorPrecision>(precision).value).width == 32);
        CHECK(std::get<cgm::BinaryIntegerPrecision>(std::get<cgm::ColorIndexPrecision>(indexPrecision).value).width == 32);
    }
    else
    {
        CHECK(std::get<cgm::ClearTextColorLimit>(std::get<cgm::ColorPrecision>(precision).value).maximum == UINT32_MAX);
        CHECK(std::get<cgm::ClearTextColorLimit>(std::get<cgm::ColorIndexPrecision>(indexPrecision).value).maximum == UINT32_MAX);
    }
    CHECK(std::get<cgm::MaximumColorIndex>(maximum).index.value == UINT32_MAX);
    CHECK(std::get<cgm::ColorValueExtent>(extent).maximum.red == 0x80000000);
    CHECK(std::get<cgm::BackgroundColor>(background).value.blue == UINT32_MAX);
    CHECK(std::get<cgm::ColorIndex>(std::get<cgm::ColorAttribute>(indexed).value).value == UINT32_MAX);
    CHECK(std::get<cgm::ColorMode>(mode) == cgm::ColorMode::Direct);
    const cgm::DirectColor value = std::get<cgm::DirectColor>(std::get<cgm::ColorAttribute>(direct).value);
    CHECK(value.red == 0x80000000);
    CHECK(value.green == 2);
    CHECK(value.blue == UINT32_MAX);
}

TEST_CASE("The reader checks colour operand counts against the active mode", "[reader][color]")
{
    const std::string operand = GENERATE("LINECOLR 1;", "LINECOLR 1,2;", "LINECOLR 1,2,256;");
    std::istringstream stream(clearBegin + "MFVERSION 1; MFELEMLIST ''; BEGPIC 'p'; COLRMODE DIRECT; BEGPICBODY;"
        + operand);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    readElements(*reader, 6);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Colour mode and attributes round trip in both encodings", "[reader][color]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream bytes;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(bytes, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(2);
    writer->metafileElementList({{2, 2}, {5, 8}});
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->colorSelectionMode(cgm::ColorMode::Direct);
    writer->markerColor(cgm::DirectColor{11, 31, 51});
    writer->endPicture();
    writer->beginPicture("p2");
    writer->beginPictureBody();
    writer->markerColor(cgm::ColorIndex{27});
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(bytes.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 6);

    const cgm::Element first = reader->next().value();
    readElements(*reader, 3);
    const cgm::Element second = reader->next().value();

    CHECK(std::get<cgm::ColorAttribute>(first).kind == cgm::ColorAttributeKind::Marker);
    CHECK(std::get<cgm::DirectColor>(std::get<cgm::ColorAttribute>(first).value).green == 31);
    CHECK(std::get<cgm::ColorIndex>(std::get<cgm::ColorAttribute>(second).value).value == 27);
}

TEST_CASE("Colour tables decode unequal raw entries at the active precision", "[reader][color]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string command = binary
        ? binaryBegin + "\x10\x22\x00\x01\x11\x62\x00\x00\x10\xe2\x00\x10\x11\x02\x00\x20\x11\x24\xff\xff\xff\xff"
          "\x00\x62\x01p\x00\x80\x54\x50\xff\xff\xff\xfe\x00\x64\x01\x2c\x01\xf4\x02\x58\x04\x00\xff\xff"s
        : clearBegin + "MFVERSION 1; MFELEMLIST ''; COLRPREC 65535; COLRINDEXPREC 4294967295; MAXCOLRINDEX 4294967295;"
          "BEGPIC 'p'; BEGPICBODY; COLRTABLE 4294967294 100 300 500 600 1024 65535;";
    std::istringstream stream(command);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 8);

    const cgm::Element element = reader->next().value();

    const cgm::ColorTable &table = std::get<cgm::ColorTable>(element);
    CHECK(table.startIndex.value == 0xfffffffe);
    REQUIRE(table.colors.size() == 2);
    CHECK(table.colors[0].red == 100);
    CHECK(table.colors[0].green == 300);
    CHECK(table.colors[0].blue == 500);
    CHECK(table.colors[1].red == 600);
    CHECK(table.colors[1].green == 1024);
    CHECK(table.colors[1].blue == 65535);
}

TEST_CASE("Readers reject incomplete colour table entries and overflowing indices", "[reader][color]")
{
    const auto fixture = GENERATE(table<cgm::Encoding, std::string>({
        {cgm::Encoding::Binary, "\x54\x43\x00\x01\x02\x00"s},
        {cgm::Encoding::Binary, "\x54\x47\xff\x00\x00\x00\x01\x02\x03\x00"s},
        {cgm::Encoding::ClearText, "COLRTABLE 0, 1,2;"},
        {cgm::Encoding::ClearText, "COLRTABLE 127 1 2 3 4 5 6;"}
    }));
    const cgm::Encoding encoding = std::get<0>(fixture);
    const std::string prefix = encoding == cgm::Encoding::Binary
        ? cgm_test::binaryMinimalDescriptor() + cgm_test::binaryFirstPictureBody()
        : cgm_test::clearMinimalDescriptor() + cgm_test::clearFirstPictureBody();
    std::istringstream stream(prefix + std::get<1>(fixture));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Raw colour tables round trip in indexed pictures", "[reader][color]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream bytes;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(bytes, encoding);
    writer->beginMetafile("table");
    writer->metafileVersion(1);
    writer->metafileElementList({{5, 34}});
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->colorTable(cgm::ColorIndex{12}, {{1, 48, 201}, {2, 64, 202}});
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(bytes.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::Element element = reader->next().value();

    const cgm::ColorTable &table = std::get<cgm::ColorTable>(element);
    CHECK(table.startIndex.value == 12);
    REQUIRE(table.colors.size() == 2);
    CHECK(table.colors[0].green == 48);
    CHECK(table.colors[1].blue == 202);
}

TEST_CASE("Colour readers apply the maximum index default to a table span", "[reader][color]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string input = binary
        ? cgm_test::binaryMinimalDescriptor() + cgm_test::binaryFirstPictureBody()
            + "\x54\x47\x3f\x00\x00\x00\x01\x02\x03\x00"s
        : cgm_test::clearMinimalDescriptor() + cgm_test::clearFirstPictureBody()
            + "COLRTABLE 63 0 0 0 1 2 3;";
    std::istringstream stream(input);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}
