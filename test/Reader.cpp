#include "ReaderFixture.h"

#include "../lib/reader_numeric.h"

#include <catch2/catch.hpp>

#include <sstream>
#include <string>

using namespace std::string_literals;

using cgm_test::binaryBegin;
using cgm_test::binaryEnd;
using cgm_test::clearBegin;
using cgm_test::clearEnd;
using cgm_test::readElements;
using cgm_test::readFailure;

TEST_CASE("The binary reader owns the metafile identifier", "[reader]")
{
    std::istringstream stream("\x00\x24\x03" "CGM"s);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);

    const std::optional<cgm::Element> element = reader->next();
    reader.reset();

    REQUIRE(element.has_value());
    REQUIRE(std::get<cgm::BeginMetafile>(*element).identifier == "CGM");
}

TEST_CASE("The reader factory rejects an unsupported encoding without consuming input", "[reader]")
{
    std::istringstream stream("unchanged");

    CHECK_THROWS_AS(cgm::createReader(stream, cgm::Encoding::Character), cgm::ReadError);

    REQUIRE(stream.peek() == 'u');
}

TEST_CASE("Short binary commands preserve their payload and alignment", "[reader]")
{
    const std::string payload = GENERATE(""s, "x"s, "xy"s);
    const std::string padding(payload.size() % 2, '\0');
    std::istringstream stream("\x00"s + static_cast<char>(payload.size()) + payload + padding
        + "\x00\x22\x01z"s);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);

    const cgm::Element first = reader->next().value();
    const cgm::Element second = reader->next().value();

    CHECK(std::get<cgm::NoOp>(first).data == std::vector<std::uint8_t>(payload.begin(), payload.end()));
    CHECK(std::get<cgm::BeginMetafile>(second).identifier == "z");
}

namespace
{

class FailingBuffer : public std::streambuf
{
    int_type underflow() override
    {
        throw std::runtime_error("Read failed");
    }
};

}

TEST_CASE("Short binary commands identify the location of physical truncation", "[reader]")
{
    const std::string bytes = GENERATE("\x00"s, "\x00\x02x"s, "\x00\x01x"s);
    std::istringstream stream(bytes);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Truncated);
    CHECK(error.location.offset == bytes.size());
    CHECK(error.element.has_value() == (bytes.size() > 1));
}

TEST_CASE("Binary reads distinguish stream failures from EOF", "[reader]")
{
    FailingBuffer buffer;
    std::istream stream(&buffer);
    if (GENERATE(false, true))
        stream.exceptions(std::ios::badbit);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::IoFailure);
    CHECK(error.location.offset == 0);
}

TEST_CASE("Long binary commands join partitions and align once", "[reader]")
{
    // ISO 8632-3 Annex B.5 uses 120 and 80 octets for a partitioned LINE.
    // Use NO-OP here to expose the same raw partition boundaries.
    const auto fixture = GENERATE(table<std::string, std::string>({
        {"\x00\x00"s, ""s},
        {"\x00\x1f"s + std::string(31, 'a') + '\0', std::string(31, 'a')},
        {"\x80\x01" "a" "\x80\x00\x00\x02" "bc\0"s, "abc"s},
        {"\x80\x78"s + std::string(120, 'a') + "\x00\x50"s + std::string(80, 'b'),
            std::string(120, 'a') + std::string(80, 'b')}
    }));
    const std::string &expected = std::get<1>(fixture);
    std::istringstream stream("\x00\x1f"s + std::get<0>(fixture) + "\x00\x22\x01z"s);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);

    const cgm::Element first = reader->next().value();
    const cgm::Element second = reader->next().value();

    CHECK(std::get<cgm::NoOp>(first).data == std::vector<std::uint8_t>(expected.begin(), expected.end()));
    CHECK(std::get<cgm::BeginMetafile>(second).identifier == "z");
}

TEST_CASE("Long binary commands report incomplete partitions", "[reader]")
{
    const std::string bytes = GENERATE("\x00\x1f\x80"s, "\x00\x1f\x80\x01x"s,
        "\x00\x1f\x00\x02x"s);
    std::istringstream stream(bytes);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Truncated);
    CHECK(error.location.offset == bytes.size());
}

TEST_CASE("Binary strings have their own continuation lengths", "[reader]")
{
    const auto fixture = GENERATE(table<std::string, std::string>({
        {"\x00\x21\x00\x00"s, ""s},
        {"\x00\x24\x03" "a\0b"s, "a\0b"s},
        {"\x00\x26\xff\x00\x03" "abc"s, "abc"s},
        {"\x00\x3f\x80\x02\xff\x80\x00\x07\x02" "ab" "\x00\x02" "c\0\x00"s, "abc\0"s}
    }));
    std::istringstream stream(std::get<0>(fixture));
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);

    const cgm::Element element = reader->next().value();

    CHECK(std::get<cgm::BeginMetafile>(element).identifier == std::get<1>(fixture));
}

TEST_CASE("An incomplete binary string stays within its command", "[reader]")
{
    std::istringstream stream("\x00\x22\x05x\x00\x40"s);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
    CHECK(stream.tellg() == std::streampos(4));
}

namespace
{

class NonSeekableBuffer : public std::streambuf
{
public:
    explicit NonSeekableBuffer(std::string bytes) : m_bytes(std::move(bytes))
    {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }

private:
    std::string m_bytes;
};

}

TEST_CASE("The reader stops at binary END METAFILE on a non-seekable stream", "[reader]")
{
    const std::string metafile = "\x00\x21\x00\x00\x10\x22\x00\x01"
        "\x11\x66\x00\x01\x00\x04\x00\x01\x00\x40"s;
    NonSeekableBuffer buffer("!" + metafile + metafile);
    std::istream stream(&buffer);
    REQUIRE(stream.get() == '!');
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    for (int i = 0; i < 3; ++i)
        REQUIRE(reader->next().has_value());

    const cgm::Element end = reader->next().value();

    CHECK(std::holds_alternative<cgm::EndMetafile>(end));
    CHECK_FALSE(reader->next());
    CHECK_FALSE(reader->next());
    const std::unique_ptr<cgm::MetafileReader> following = cgm::createReader(stream, cgm::Encoding::Binary);
    CHECK(std::holds_alternative<cgm::BeginMetafile>(following->next().value()));
}

TEST_CASE("Physical EOF before END METAFILE is truncation", "[reader]")
{
    std::istringstream stream("\x00\x21\x00\x00"s);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    REQUIRE(reader->next().has_value());

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Truncated);
    CHECK(error.location.offset == 4);
}

TEST_CASE("The reader stops at clear-text ENDMF on a non-seekable stream", "[reader]")
{
    const char separator = GENERATE(';', '/');
    const std::string metafile = "BEGMF 'vector'"s + separator + " MFVERSION 1" + separator
        + " MFELEMLIST 'LINE'" + separator + " ENDMF" + separator;
    NonSeekableBuffer buffer("!" + metafile + metafile);
    std::istream stream(&buffer);
    REQUIRE(stream.get() == '!');
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);

    const cgm::Element begin = reader->next().value();
    REQUIRE(reader->next().has_value());
    REQUIRE(reader->next().has_value());
    const cgm::Element end = reader->next().value();

    CHECK(std::get<cgm::BeginMetafile>(begin).identifier == "vector");
    CHECK(std::holds_alternative<cgm::EndMetafile>(end));
    CHECK_FALSE(reader->next());
    const std::unique_ptr<cgm::MetafileReader> following = cgm::createReader(stream, cgm::Encoding::ClearText);
    CHECK(std::holds_alternative<cgm::BeginMetafile>(following->next().value()));
}

TEST_CASE("Clear text requires an element terminator", "[reader]")
{
    std::istringstream stream("BEGMF 'vector'");
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Truncated);
    CHECK(error.location.offset == 14);
}

TEST_CASE("Clear-text spelling and separators preserve quoted data", "[reader]")
{
    const auto fixture = GENERATE(table<std::string, std::string>({
        {"$b_Eg$mF%comment%\v\f\b\t'k_$%/'/", "k_$%/"},
        {"BEGMF 'isn''t';", "isn't"},
        {"begmf \"a\"\"b\";", "a\"b"}
    }));
    std::istringstream stream(std::get<0>(fixture));
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);

    const cgm::Element element = reader->next().value();

    CHECK(std::get<cgm::BeginMetafile>(element).identifier == std::get<1>(fixture));
}

TEST_CASE("Clear text distinguishes commas from soft separators", "[reader]")
{
    std::istringstream stream("BEGMF , 'name';");
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Unterminated clear-text strings and comments report their EOF location", "[reader]")
{
    const char delimiter = GENERATE('\'', '%');
    std::istringstream stream("BEGMF\r\n "s + delimiter + "xy");
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Truncated);
    CHECK(error.location.offset == 11);
    CHECK(error.location.line == 2);
    CHECK(error.location.column == 5);
    REQUIRE(error.element.has_value());
    CHECK(error.element->elementId == 1);
}

TEST_CASE("The clear-text integer parser decodes decimal and based operands", "[reader]")
{
    const auto fixture = GENERATE(table<std::string_view, std::int64_t>({
        {"0", 0}, {"+10", 10}, {"-16#FF", -255}, {"2#1010", 10}, {"16#f", 15},
        {"-9223372036854775808", INT64_MIN}, {"9223372036854775807", INT64_MAX}
    }));

    const std::optional<std::int64_t> value = cgm::detail::clearInteger(std::get<0>(fixture));

    CHECK(value == std::get<1>(fixture));
}

TEST_CASE("The clear-text integer parser rejects incomplete or out-of-range operands", "[reader]")
{
    const std::string_view input = GENERATE("", "+", "2#102", "17#1", "1#0",
        "16#", "02#1", "123X", "9223372036854775808", "-9223372036854775809", "1,000");

    CHECK_THROWS_AS(cgm::detail::clearInteger(input), std::invalid_argument);
}

TEST_CASE("The clear-text integer parser preserves omitted operands", "[reader]")
{
    const std::optional<std::string_view> input;

    const std::optional<std::int64_t> value = cgm::detail::clearInteger(input);

    CHECK_FALSE(value.has_value());
}

TEST_CASE("The clear-text real parser accepts point, exponent and integer forms", "[reader]")
{
    const auto fixture = GENERATE(table<std::string_view, double>({
        {".5", 0.5}, {"+2.", 2}, {"-2.5e+2", -250}, {"1E-2", 0.01}, {"12", 12}
    }));

    const double value = cgm::detail::clearReal(std::get<0>(fixture));

    CHECK(value == Approx(std::get<1>(fixture)));
}

TEST_CASE("The clear-text real parser rejects partial tokens and out-of-range values", "[reader]")
{
    const std::string_view input = GENERATE("", ".", "+", "+-1", "1E", "1E+", "1.2X", "1,5",
        "INF", "NaN", "0X2P0", "16#F", "1E999", "1E-999");

    CHECK_THROWS_AS(cgm::detail::clearReal(input), std::invalid_argument);
}

namespace
{

const std::string binaryVersion = "\x10\x22\x00\x01"s;
const std::string binaryList = "\x11\x66\x00\x01\x00\x04\x00\x01"s;
const std::string clearVersion = "MFVERSION 1;";
const std::string clearList = "MFELEMLIST 'LiNe';";

}

TEST_CASE("The minimum metafile descriptor accepts either required element order", "[reader]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool listFirst = GENERATE(false, true);
    const bool binary = encoding == cgm::Encoding::Binary;
    const std::string &version = binary ? binaryVersion : clearVersion;
    const std::string &list = binary ? binaryList : clearList;
    const std::string description = binary ? "\x10\x42\x01x"s : "MFDESC 'x';"s;
    std::istringstream stream((binary ? binaryBegin : clearBegin)
        + (listFirst ? list + version : version + list) + description
        + (binary ? binaryEnd : clearEnd));
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    REQUIRE(std::holds_alternative<cgm::BeginMetafile>(reader->next().value()));

    const cgm::Element first = reader->next().value();
    const cgm::Element second = reader->next().value();
    const cgm::Element text = reader->next().value();

    CHECK(std::get<cgm::MetafileVersion>(listFirst ? second : first).version == 1);
    const std::vector<cgm::ElementId> &elements =
        std::get<cgm::MetafileElementList>(listFirst ? first : second).elements;
    REQUIRE(elements.size() == 1);
    CHECK(elements.front().elementClass == 4);
    CHECK(elements.front().elementId == 1);
    CHECK(std::get<cgm::MetafileDescription>(text).description == "x");
    CHECK(std::holds_alternative<cgm::EndMetafile>(reader->next().value()));
}

TEST_CASE("The reader requires exactly one version and one element list", "[reader]")
{
    const auto fixture = GENERATE(table<std::string, bool>({
        {"MFVERSION 1;", false},
        {"MFELEMLIST 'LINE';", false},
        {"MFVERSION 1;", true},
        {"MFELEMLIST 'LINE';", true}
    }));
    const std::string initial = std::get<1>(fixture) ? clearVersion + clearList : ""s;
    std::istringstream stream(clearBegin + initial + std::get<0>(fixture) + clearEnd);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    REQUIRE(reader->next().has_value());
    if (std::get<1>(fixture))
    {
        REQUIRE(reader->next().has_value());
        REQUIRE(reader->next().has_value());
    }
    else
        REQUIRE(reader->next().has_value());

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("The reader reports unsupported versions and commands", "[reader]")
{
    const bool version = GENERATE(false, true);
    const std::string command = version ? "MFVERSION 5;" : "UNKNOWNCOMMAND;";
    std::istringstream stream(clearBegin + command);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    REQUIRE(reader->next().has_value());

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Unsupported);
    CHECK(error.element.has_value() == version);
}

namespace
{

const std::string binaryPicture = "\x00\x62\x01p"s;
const std::string binaryBody = "\x00\x80"s;
const std::string binaryEndPicture = "\x00\xa0"s;
const std::string clearPicture = "BEGPIC 'p';";
const std::string clearBody = "BEGPICBODY;";
const std::string clearEndPicture = "ENDPIC;";

}

TEST_CASE("The reader enters and leaves consecutive pictures", "[reader]")
{
    // ISO 8632-1, 6.11: picture descriptor and picture body are separate states.
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    const std::string descriptor = binary ? binaryBegin + binaryVersion + binaryList :
        clearBegin + clearVersion + clearList;
    const std::string picture = binary ? binaryPicture + binaryBody + binaryEndPicture :
        clearPicture + clearBody + clearEndPicture;
    std::istringstream stream(descriptor + picture + picture + (binary ? binaryEnd : clearEnd));
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 3);

    for (int i = 0; i < 2; ++i)
    {
        const cgm::Element begin = reader->next().value();
        const cgm::Element body = reader->next().value();
        const cgm::Element end = reader->next().value();

        CHECK(std::get<cgm::BeginPicture>(begin).identifier == "p");
        CHECK(std::holds_alternative<cgm::BeginPictureBody>(body));
        CHECK(std::holds_alternative<cgm::EndPicture>(end));
    }
    CHECK(std::holds_alternative<cgm::EndMetafile>(reader->next().value()));
}

TEST_CASE("The reader rejects elements in the wrong picture state", "[reader]")
{
    const auto fixture = GENERATE(table<std::string, int>({
        {clearPicture + clearEndPicture, 1},
        {clearPicture + clearBody + "MFDESC 'late';", 2},
        {clearBody, 0},
        {clearPicture + clearEnd, 1}
    }));
    std::istringstream stream(clearBegin + clearVersion + clearList + std::get<0>(fixture));
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    readElements(*reader, 3 + std::get<1>(fixture));

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

namespace
{

std::string shortBinaryCommand(int elementClass, int id, std::string parameters)
{
    REQUIRE(parameters.size() <= 30);
    const unsigned int word = (static_cast<unsigned int>(elementClass) << 12)
        | (static_cast<unsigned int>(id) << 5) | static_cast<unsigned int>(parameters.size());
    std::string command{static_cast<char>(word >> 8), static_cast<char>(word & 255)};
    command += parameters;
    if (parameters.size() % 2 != 0)
        command.push_back('\0');
    return command;
}

std::string positiveBinaryInteger(int value, int width)
{
    std::string bytes(static_cast<std::size_t>(width / 8), '\0');
    bytes.back() = static_cast<char>(value);
    return bytes;
}

}

TEST_CASE("Binary integer and index widths affect their own operand types", "[reader]")
{
    const int integerWidth = GENERATE(8, 16, 24, 32);
    const int indexWidth = GENERATE(8, 16, 24, 32);
    const std::string listData = positiveBinaryInteger(1, integerWidth)
        + positiveBinaryInteger(4, indexWidth) + positiveBinaryInteger(1, indexWidth);
    std::istringstream stream(binaryBegin
        + shortBinaryCommand(1, 4, positiveBinaryInteger(integerWidth, 16))
        + shortBinaryCommand(1, 6, positiveBinaryInteger(indexWidth, integerWidth))
        + shortBinaryCommand(1, 1, positiveBinaryInteger(1, integerWidth))
        + shortBinaryCommand(1, 11, listData) + binaryEnd);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 1);

    const cgm::Element integer = reader->next().value();
    const cgm::Element index = reader->next().value();
    const cgm::Element version = reader->next().value();
    const cgm::Element list = reader->next().value();

    CHECK(std::get<cgm::BinaryIntegerPrecision>(std::get<cgm::IntegerPrecision>(integer).value).width
        == integerWidth);
    CHECK(std::get<cgm::BinaryIntegerPrecision>(std::get<cgm::IndexPrecision>(index).value).width
        == indexWidth);
    CHECK(std::get<cgm::MetafileVersion>(version).version == 1);
    const std::vector<cgm::ElementId> &elements = std::get<cgm::MetafileElementList>(list).elements;
    REQUIRE(elements.size() == 1);
    CHECK(elements.front().elementClass == 4);
    CHECK(elements.front().elementId == 1);
}

TEST_CASE("Clear text retains the independently declared integer and index ranges", "[reader]")
{
    std::istringstream stream(clearBegin + "INTEGERPREC -9223372036854775808,100;"
        "INDEXPREC -10 9223372036854775807;");
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    readElements(*reader, 1);

    const cgm::Element integer = reader->next().value();
    const cgm::Element index = reader->next().value();

    const cgm::ClearTextIntegerRange &intRange =
        std::get<cgm::ClearTextIntegerRange>(std::get<cgm::IntegerPrecision>(integer).value);
    const cgm::ClearTextIntegerRange &indexRange =
        std::get<cgm::ClearTextIntegerRange>(std::get<cgm::IndexPrecision>(index).value);
    CHECK(intRange.minimum == INT64_MIN);
    CHECK(intRange.maximum == 100);
    CHECK(indexRange.minimum == -10);
    CHECK(indexRange.maximum == INT64_MAX);
}

TEST_CASE("The reader rejects invalid integer precision declarations", "[reader]")
{
    const auto fixture = GENERATE(table<cgm::Encoding, std::string>({
        {cgm::Encoding::Binary, binaryBegin + "\x10\x82\x00\x20\x10\x84\x80\x00\x00\x00"s},
        {cgm::Encoding::Binary, binaryBegin + "\x10\x82\x00\x20\x10\xc4\x00\x00\x00\x0c"s},
        {cgm::Encoding::ClearText, clearBegin + "INTEGERPREC -1,1; INDEXPREC 1,-1;"},
        {cgm::Encoding::ClearText, clearBegin + "INDEXPREC 0,1; INTEGERPREC -1,,1;"}
    }));
    std::istringstream stream(std::get<1>(fixture));
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, std::get<0>(fixture));
    readElements(*reader, 2);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Binary real precision reads a fixed-width enumeration and active-width integers", "[reader]")
{
    const auto fixture = GENERATE(table<cgm::RealPrecision, int, int>({
        {cgm::RealPrecision::Floating, 9, 23}, {cgm::RealPrecision::Floating, 12, 52},
        {cgm::RealPrecision::Fixed, 16, 16}, {cgm::RealPrecision::Fixed, 32, 32}
    }));
    const int integerWidth = GENERATE(8, 24);
    const cgm::RealPrecision format = std::get<0>(fixture);
    const std::string data = positiveBinaryInteger(static_cast<int>(format), 16)
        + positiveBinaryInteger(std::get<1>(fixture), integerWidth)
        + positiveBinaryInteger(std::get<2>(fixture), integerWidth);
    std::istringstream stream(binaryBegin
        + shortBinaryCommand(1, 4, positiveBinaryInteger(integerWidth, 16))
        + shortBinaryCommand(1, 5, data));
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 2);

    const cgm::Element element = reader->next().value();

    const cgm::BinaryRealPrecision &precision =
        std::get<cgm::BinaryRealPrecision>(std::get<cgm::GeneralRealPrecision>(element).value);
    CHECK(precision.representation == format);
    CHECK(precision.exponentOrWholeWidth == std::get<1>(fixture));
    CHECK(precision.fractionWidth == std::get<2>(fixture));
}

TEST_CASE("Clear-text real precision retains range and decimal accuracy", "[reader]")
{
    std::istringstream stream(clearBegin + "REALPREC -1.25E+2, 75.5 7;");
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    readElements(*reader, 1);

    const cgm::Element element = reader->next().value();

    const cgm::ClearTextRealPrecision &precision =
        std::get<cgm::ClearTextRealPrecision>(std::get<cgm::GeneralRealPrecision>(element).value);
    CHECK(precision.minimum == Approx(-125));
    CHECK(precision.maximum == Approx(75.5));
    CHECK(precision.digits == 7);
}

TEST_CASE("The reader rejects invalid general real precision declarations", "[reader]")
{
    const auto fixture = GENERATE(table<cgm::Encoding, std::string>({
        {cgm::Encoding::Binary, binaryBegin + "\x10\xa6\xff\xff\x00\x09\x00\x17"s},
        {cgm::Encoding::Binary, binaryBegin + "\x10\xa6\x00\x01\x00\x10\x00\x20"s},
        {cgm::Encoding::ClearText, clearBegin + "REALPREC 2.5 1.0 4;"},
        {cgm::Encoding::ClearText, clearBegin + "REALPREC -1 1 -1;"}
    }));
    std::istringstream stream(std::get<1>(fixture));
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, std::get<0>(fixture));
    readElements(*reader, 1);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

namespace
{

void checkPoint(const cgm::Point<std::int64_t> &point, std::int64_t x, std::int64_t y)
{
    CHECK(point.x == x);
    CHECK(point.y == y);
}

const std::string binaryPicturePrefix = binaryBegin + binaryVersion + binaryList + binaryPicture + binaryBody;
const std::string clearPicturePrefix = clearBegin + clearVersion + clearList + clearPicture + clearBody;

}

TEST_CASE("Binary polyline uses VDC width independently of general integer width", "[reader]")
{
    const auto fixture = GENERATE(table<int, std::string, std::int64_t>({
        {16, "\x80\x00\x7f\xff\xff\xff\x00\x00"s, -32768},
        {24, "\x80\x00\x00\x7f\xff\xff\xff\xff\xff\x00\x00\x00"s, -8388608},
        {32, "\x80\x00\x00\x00\x7f\xff\xff\xff\xff\xff\xff\xff\x00\x00\x00\x00"s, INT32_MIN}
    }));
    const int width = std::get<0>(fixture);
    std::istringstream stream(binaryBegin + "\x10\x82\x00\x08\x10\x62\x00\x00"s
        + shortBinaryCommand(1, 1, "\x01"s)
        + shortBinaryCommand(1, 11, "\x01\x00\x04\x00\x01"s)
        + binaryPicture + binaryBody
        + shortBinaryCommand(3, 1, positiveBinaryInteger(width, 8))
        + shortBinaryCommand(4, 1, std::get<1>(fixture)));
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 2);

    const cgm::Element type = reader->next().value();
    readElements(*reader, 4);
    const cgm::Element precision = reader->next().value();
    const cgm::Element element = reader->next().value();

    CHECK(std::get<cgm::VdcType>(type) == cgm::VdcType::Integer);
    CHECK(std::get<cgm::BinaryIntegerPrecision>(std::get<cgm::VdcIntegerPrecision>(precision).value).width
        == width);
    const std::vector<cgm::Point<std::int64_t>> &points = std::get<cgm::IntegerPolyline>(element).points;
    REQUIRE(points.size() == 2);
    checkPoint(points[0], std::get<2>(fixture), -std::get<2>(fixture) - 1);
    checkPoint(points[1], -1, 0);
}

TEST_CASE("Clear-text polyline uses its VDC range and case-insensitive type", "[reader]")
{
    const std::string line = GENERATE("LINE (-90000,90000) (2 3);", "LINE -90000 90000, 2,3;");
    std::istringstream stream(clearBegin + "VDCTYPE inT_e$ger; INTEGERPREC -3 3;"
        + clearVersion + clearList + clearPicture + clearBody + "VDCINTEGERPREC -90000 90000;" + line);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    readElements(*reader, 1);

    const cgm::Element type = reader->next().value();
    readElements(*reader, 5);
    const cgm::Element precision = reader->next().value();
    const cgm::Element element = reader->next().value();

    CHECK(std::get<cgm::VdcType>(type) == cgm::VdcType::Integer);
    const cgm::ClearTextIntegerRange &range =
        std::get<cgm::ClearTextIntegerRange>(std::get<cgm::VdcIntegerPrecision>(precision).value);
    CHECK(range.minimum == -90000);
    CHECK(range.maximum == 90000);
    const std::vector<cgm::Point<std::int64_t>> &points = std::get<cgm::IntegerPolyline>(element).points;
    REQUIRE(points.size() == 2);
    checkPoint(points[0], -90000, 90000);
    checkPoint(points[1], 2, 3);
}

TEST_CASE("Integer polylines reject incomplete pairs, out-of-range points and short lists", "[reader]")
{
    const auto fixture = GENERATE(table<cgm::Encoding, std::string>({
        {cgm::Encoding::Binary, shortBinaryCommand(4, 1, std::string(6, '\0'))},
        {cgm::Encoding::Binary, shortBinaryCommand(4, 1, std::string(4, '\0'))},
        {cgm::Encoding::ClearText, "LINE (0,0) (1);"},
        {cgm::Encoding::ClearText, "LINE 0,0 1,;"},
        {cgm::Encoding::ClearText, "LINE 0,0;"},
        {cgm::Encoding::ClearText, "LINE (0,0)(1,2);"},
        {cgm::Encoding::ClearText, "LINE 0,0 32768,1;"}
    }));
    const cgm::Encoding encoding = std::get<0>(fixture);
    const std::string &prefix = encoding == cgm::Encoding::Binary ? binaryPicturePrefix : clearPicturePrefix;
    std::istringstream stream(prefix + std::get<1>(fixture));
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Binary VDC integer precision rejects the general integer width of eight bits", "[reader]")
{
    std::istringstream stream(binaryPicturePrefix + "\x30\x22\x00\x08"s);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 5);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Each picture starts with the encoding's default VDC integer precision", "[reader]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    const std::string bytes = binary ?
        binaryPicturePrefix + "\x30\x22\x00\x18"s + binaryEndPicture + binaryPicture + binaryBody
            + "\x40\x28\xff\xff\x00\x00\x00\x02\x00\x03"s :
        clearPicturePrefix + "VDCINTEGERPREC 0 10;" + clearEndPicture + clearPicture + clearBody + "LINE -1,0 2,3;";
    std::istringstream stream(bytes);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 9);

    const cgm::Element element = reader->next().value();

    const std::vector<cgm::Point<std::int64_t>> &points = std::get<cgm::IntegerPolyline>(element).points;
    REQUIRE(points.size() == 2);
    checkPoint(points.front(), -1, 0);
}

TEST_CASE("The Annex B partition layout delivers all fifty integer polyline points", "[reader]")
{
    // ISO 8632-3 Annex B.5 specifies thirty points, then twenty.
    std::string partitions = "\x40\x3f\x80\x78"s;
    for (int i = 1; i <= 50; ++i)
    {
        if (i == 31)
            partitions += "\x00\x50"s;
        partitions += positiveBinaryInteger(i, 16) + positiveBinaryInteger(i + 1, 16);
    }
    std::istringstream stream(binaryPicturePrefix + partitions);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 5);

    const cgm::Element element = reader->next().value();

    const std::vector<cgm::Point<std::int64_t>> &points = std::get<cgm::IntegerPolyline>(element).points;
    REQUIRE(points.size() == 50);
    for (std::size_t i = 0; i < points.size(); ++i)
        checkPoint(points[i], i + 1, i + 2);
}

TEST_CASE("The reader interoperates with the writer's integer polyline baseline", "[reader]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream bytes;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(bytes, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(1);
    writer->metafileElementList({{0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 1}, {1, 11}, {4, 1}});
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->polyline({{-5, 1}, {2, 3}});
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(bytes.str());
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::Element element = reader->next().value();

    const std::vector<cgm::Point<std::int64_t>> &points = std::get<cgm::IntegerPolyline>(element).points;
    REQUIRE(points.size() == 2);
    checkPoint(points[0], -5, 1);
    checkPoint(points[1], 2, 3);
    readElements(*reader, 2);
    CHECK_FALSE(reader->next());
}

TEST_CASE("Clear-text polyline truncation keeps its error kind with stream exceptions", "[reader]")
{
    std::istringstream stream(clearPicturePrefix + "LINE 0,0 1,2");
    stream.exceptions(std::ios::eofbit);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    readElements(*reader, 5);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Truncated);
}

namespace
{

const std::string binaryRealDescriptor = binaryBegin + binaryVersion + "\x10\x62\x00\x01"
    "\x11\x7f\x00\x2e\x00\x0b"
    "\x00\x00\x00\x01\x00\x00\x00\x02\x00\x00\x00\x03\x00\x00\x00\x04\x00\x00\x00\x05"
    "\x00\x01\x00\x01\x00\x01\x00\x03\x00\x01\x00\x05\x00\x01\x00\x0b"
    "\x00\x03\x00\x02\x00\x04\x00\x01"s;
const std::string binaryRealPicture = binaryRealDescriptor + binaryPicture + binaryBody;

void checkRealCoordinate(const cgm::RealVdcCoordinate &actual, const cgm::RealVdcCoordinate &expected)
{
    REQUIRE(actual.index() == expected.index());
    if (const double *value = std::get_if<double>(&expected))
    {
        CHECK(std::get<double>(actual) == *value);
    }
    else
    {
        const cgm::FixedPointReal &actualFixed = std::get<cgm::FixedPointReal>(actual);
        const cgm::FixedPointReal &expectedFixed = std::get<cgm::FixedPointReal>(expected);
        CHECK(actualFixed.whole == expectedFixed.whole);
        CHECK(actualFixed.fraction == expectedFixed.fraction);
    }
}

void checkRealPolyline(const cgm::Element &element, const std::vector<cgm::RealVdcPoint> &expected)
{
    const std::vector<cgm::RealVdcPoint> &points = std::get<cgm::RealPolyline>(element).points;
    REQUIRE(points.size() == expected.size());
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        checkRealCoordinate(points[i].x, expected[i].x);
        checkRealCoordinate(points[i].y, expected[i].y);
    }
}

}

TEST_CASE("Binary real polylines retain the coordinates at their declared VDC precision", "[reader][vdc]")
{
    const auto fixture = GENERATE(table<cgm::RealPrecision, int, int, std::string, std::vector<cgm::RealVdcPoint>>({
        {cgm::RealPrecision::Fixed, 16, 16,
            "\x40\x30\x00\x01\x40\x00\xff\xfd\xc0\x00\xff\xff\xc0\x00\x00\x00\x80\x00"s,
            {{cgm::FixedPointReal{1, 0x40000000}, cgm::FixedPointReal{-3, 0xc0000000}},
                {cgm::FixedPointReal{-1, 0xc0000000}, cgm::FixedPointReal{0, 0x80000000}}}},
        {cgm::RealPrecision::Fixed, 32, 32,
            "\x40\x3f\x00\x20\x80\x00\x00\x00\x00\x00\x00\x01\x00\x00\x00\x02\x00\x00\x00\x01"
            "\x00\x00\x00\x00\x40\x00\x00\x00\xff\xff\xff\xff\x80\x00\x00\x00"s,
            {{cgm::FixedPointReal{INT32_MIN, 1}, cgm::FixedPointReal{2, 1}},
                {cgm::FixedPointReal{0, 0x40000000}, cgm::FixedPointReal{-1, 0x80000000}}}},
        {cgm::RealPrecision::Floating, 9, 23,
            "\x40\x30\x3f\xa0\x00\x00\xc0\x20\x00\x00\xbe\x80\x00\x00\x40\x60\x00\x00"s,
            {{1.25, -2.5}, {-0.25, 3.5}}},
        {cgm::RealPrecision::Floating, 12, 52,
            "\x40\x3f\x00\x20\x3f\xf0\x00\x00\x00\x00\x00\x01\xbf\xb0\x00\x00\x00\x00\x00\x00"
            "\x3f\xc0\x00\x00\x00\x00\x00\x00\xbf\xf8\x00\x00\x00\x00\x00\x00"s,
            {{1.0000000000000002, -0.0625}, {0.125, -1.5}}}
    }));
    const cgm::RealPrecision representation = std::get<0>(fixture);
    const std::string precision = shortBinaryCommand(3, 2,
        positiveBinaryInteger(static_cast<int>(representation), 16)
        + positiveBinaryInteger(std::get<1>(fixture), 16) + positiveBinaryInteger(std::get<2>(fixture), 16));
    std::istringstream stream(binaryRealDescriptor + "\x10\xa6\x00\x01\x00\x20\x00\x20"s + binaryPicture
        + binaryBody + precision + std::get<3>(fixture) + binaryEndPicture + binaryEnd);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 2);
    const cgm::Element type = reader->next().value();
    readElements(*reader, 4);

    const cgm::Element declaration = reader->next().value();
    const cgm::Element polyline = reader->next().value();
    reader.reset();

    CHECK(std::get<cgm::VdcType>(type) == cgm::VdcType::Real);
    const cgm::BinaryRealPrecision &format =
        std::get<cgm::BinaryRealPrecision>(std::get<cgm::VdcRealPrecision>(declaration).value);
    CHECK(format.representation == representation);
    CHECK(format.exponentOrWholeWidth == std::get<1>(fixture));
    CHECK(format.fractionWidth == std::get<2>(fixture));
    checkRealPolyline(polyline, std::get<4>(fixture));
}

TEST_CASE("Binary real polylines distinguish truncation from an incomplete point pair", "[reader][vdc]")
{
    const auto fixture = GENERATE(table<std::string, cgm::ReadErrorKind>({
        {"\x40\x30"s + std::string(15, '\0'), cgm::ReadErrorKind::Truncated},
        {"\x40\x2c"s + std::string(12, '\0'), cgm::ReadErrorKind::Malformed}
    }));
    std::istringstream stream(binaryRealPicture + std::get<0>(fixture));
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 6);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == std::get<1>(fixture));
    REQUIRE(error.element);
    CHECK(error.element->elementClass == 4);
    CHECK(error.element->elementId == 1);
}

TEST_CASE("A new binary picture restores the default real VDC precision", "[reader][vdc]")
{
    std::istringstream stream(binaryRealPicture + "\x30\x46\x00\x00\x00\x0c\x00\x34"s
        + binaryEndPicture + binaryPicture + binaryBody
        + "\x40\x30\x00\x00\xc0\x00\xff\xff\x80\x00\x00\x01\x00\x00\x00\x00\x00\x00"s);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 10);

    const cgm::Element polyline = reader->next().value();

    checkRealPolyline(polyline,
        {{cgm::FixedPointReal{0, 0xc0000000}, cgm::FixedPointReal{-1, 0x80000000}},
            {cgm::FixedPointReal{1, 0}, cgm::FixedPointReal{0, 0}}});
}

TEST_CASE("Binary real VDC polylines round trip through the writer and reader", "[reader][vdc]")
{
    const bool fixed = GENERATE(false, true);
    const std::vector<cgm::RealVdcPoint> points = fixed
        ? std::vector<cgm::RealVdcPoint>{{cgm::FixedPointReal{INT32_MAX, 1}, cgm::FixedPointReal{-1, 1}},
            {cgm::FixedPointReal{2, 0x40000000}, cgm::FixedPointReal{0, 0x80000000}}}
        : std::vector<cgm::RealVdcPoint>{{-3.5, 1.0000000000000002}, {2.25, 0.5}};
    std::ostringstream bytes;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(bytes, cgm::Encoding::Binary);
    writer->beginMetafile("real");
    writer->metafileVersion(1);
    writer->vdcType(cgm::VdcType::Real);
    writer->metafileElementList({{0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 1}, {1, 3}, {1, 11}, {3, 2}, {4, 1}});
    writer->beginPicture("picture");
    writer->beginPictureBody();
    writer->vdcRealPrecisionBinary(fixed ? cgm::RealPrecision::Fixed : cgm::RealPrecision::Floating,
        fixed ? 32 : 12, fixed ? 32 : 52);
    writer->polylineReal(points);
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(bytes.str());
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 7);

    const cgm::Element polyline = reader->next().value();

    checkRealPolyline(polyline, points);
    readElements(*reader, 2);
    CHECK_FALSE(reader->next());
}

namespace
{

const std::string clearRealPicture = clearBegin + clearVersion + "VDCTYPE REAL;"
    "MFELEMLIST 'LINE VDCTYPE VDCREALPREC';" + clearPicture + clearBody;

}

TEST_CASE("Clear text reads fractional VDC points with the picture range", "[reader][vdc]")
{
    const std::string line = GENERATE("LINE (1.25,-2.5) (.125 3.75);", "LINE 1.25 -2.5, .125, 3.75;");
    std::istringstream stream(clearRealPicture + "VDCREALPREC -4,4 12;" + line);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    readElements(*reader, 6);

    const cgm::Element declaration = reader->next().value();
    const cgm::Element polyline = reader->next().value();

    const cgm::ClearTextRealPrecision &precision =
        std::get<cgm::ClearTextRealPrecision>(std::get<cgm::VdcRealPrecision>(declaration).value);
    CHECK(precision.minimum == -4.0);
    CHECK(precision.maximum == 4.0);
    CHECK(precision.digits == 12);
    checkRealPolyline(polyline, {{1.25, -2.5}, {0.125, 3.75}});
}

TEST_CASE("Clear text rejects invalid real VDC point groups and ranges", "[reader][vdc]")
{
    const std::string suffix = GENERATE("LINE (0.25,0.5) (0.75);", "LINE (0.25,0.5,0.75) (0.75,1.0);",
        "LINE (0.25,0.5) (0.75,1.125);",
        "VDCREALPREC -3 3 4; ENDPIC; BEGPIC 'second'; BEGPICBODY; LINE (0.25,0.5) (0.75,1.125);");
    std::istringstream stream(clearRealPicture + suffix);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    readElements(*reader, suffix.front() == 'V' ? 10 : 6);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Clear-text real VDC polylines round trip through writer and reader", "[reader][vdc]")
{
    const std::vector<cgm::RealVdcPoint> points{{0.125, -1.25}, {3.5, 2.25}};
    std::ostringstream bytes;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(bytes, cgm::Encoding::ClearText);
    writer->beginMetafile("real");
    writer->metafileVersion(1);
    writer->vdcType(cgm::VdcType::Real);
    writer->metafileElementList({{0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 1}, {1, 3}, {1, 11}, {3, 2}, {4, 1}});
    writer->beginPicture("picture");
    writer->beginPictureBody();
    writer->vdcRealPrecisionClearText(-4, 4, 12);
    writer->polylineReal(points);
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(bytes.str());
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText);
    readElements(*reader, 7);

    const cgm::Element polyline = reader->next().value();

    checkRealPolyline(polyline, points);
    readElements(*reader, 2);
    CHECK_FALSE(reader->next());
}


TEST_CASE("Readers deliver marker and polygon lists on both VDC types", "[reader][vdc]")
{
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    const bool polygon = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string prefix = binary ? (real ? binaryRealPicture : binaryPicturePrefix)
                                     : (real ? clearRealPicture : clearPicturePrefix);
    std::string parameters;
    const int count = polygon ? 3 : 1;
    for (int i = 0; i < count; ++i)
    {
        if (binary)
            parameters += real ? "\x00\x00\x40\x00\x00\x00\xc0\x00"s : "\x00\x01\xff\xfe"s;
        else
            parameters += real ? " (0.25,0.75)" : " (1,-2)";
    }
    const std::string command = binary ? shortBinaryCommand(4, polygon ? 7 : 3, parameters)
        : (polygon ? "POLYGON" : "MARKER") + parameters + ';';
    std::istringstream stream(prefix + command);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, real ? 6 : 5);

    const cgm::Element element = reader->next().value();

    const cgm::VdcPointList &points = polygon ? std::get<cgm::Polygon>(element).points
                                               : std::get<cgm::Polymarker>(element).points;
    if (real)
    {
        const std::vector<cgm::RealVdcPoint> &coordinates = std::get<std::vector<cgm::RealVdcPoint>>(points);
        REQUIRE(coordinates.size() == static_cast<std::size_t>(count));
        for (const cgm::RealVdcPoint &point : coordinates)
        {
            checkRealCoordinate(point.x, binary ? cgm::RealVdcCoordinate{cgm::FixedPointReal{0, 0x40000000}}
                                                : cgm::RealVdcCoordinate{0.25});
            checkRealCoordinate(point.y, binary ? cgm::RealVdcCoordinate{cgm::FixedPointReal{0, 0xc0000000}}
                                                : cgm::RealVdcCoordinate{0.75});
        }
    }
    else
    {
        const std::vector<cgm::Point<std::int64_t>> &coordinates =
            std::get<std::vector<cgm::Point<std::int64_t>>>(points);
        REQUIRE(coordinates.size() == static_cast<std::size_t>(count));
        for (const cgm::Point<std::int64_t> &point : coordinates)
            checkPoint(point, 1, -2);
    }
}

TEST_CASE("Marker and polygon decoders reject too few or incomplete points", "[reader][vdc]")
{
    const auto fixture = GENERATE(table<cgm::Encoding, std::string>({
        {cgm::Encoding::Binary, "\x40\x60"s},
        {cgm::Encoding::Binary, "\x40\xe8"s + std::string(8, '\0')},
        {cgm::Encoding::Binary, "\x40\x62\x00\x00"s},
        {cgm::Encoding::ClearText, "MARKER;"},
        {cgm::Encoding::ClearText, "POLYGON (0,0) (1,1);"},
        {cgm::Encoding::ClearText, "MARKER (1);"}
    }));
    const cgm::Encoding encoding = std::get<0>(fixture);
    const std::string &prefix = encoding == cgm::Encoding::Binary ? binaryPicturePrefix : clearPicturePrefix;
    std::istringstream stream(prefix + std::get<1>(fixture));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}


TEST_CASE("Readers retain VDC extent and clip rectangle corner order", "[reader][vdc]")
{
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string prefix = binary
        ? (real ? binaryRealDescriptor : binaryBegin + binaryVersion + binaryList) + binaryPicture
        : (real ? clearBegin + clearVersion + "VDCTYPE REAL;" + clearList
                : clearBegin + clearVersion + clearList) + clearPicture;
    const std::string coordinates = real ? "\0\0\xe0\0\0\0\xc0\0\0\0\x40\0\0\0\x20\0"s
        : "\x00\x07\x00\x06\x00\x02\x00\x01"s;
    const std::string clearCoordinates = real ? " (0.875,0.75) (0.25,0.125);" : " (7,6) (2,1);";
    const std::string commands = binary
        ? shortBinaryCommand(2, 6, coordinates) + binaryBody + shortBinaryCommand(3, 5, coordinates)
        : "VDCEXT" + clearCoordinates + clearBody + "CLIPRECT" + clearCoordinates;
    std::istringstream stream(prefix + commands);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, real ? 5 : 4);

    const cgm::Element extent = reader->next().value();
    readElements(*reader, 1);
    const cgm::Element clip = reader->next().value();

    for (const cgm::VdcRectangle *rectangle : {&std::get<cgm::VdcExtent>(extent).corners,
        &std::get<cgm::ClipRectangle>(clip).corners})
    {
        if (real)
        {
            const cgm::RealVdcRectangle &corners = std::get<cgm::RealVdcRectangle>(*rectangle);
            checkRealCoordinate(corners[0].x, binary ? cgm::RealVdcCoordinate{cgm::FixedPointReal{0, 0xe0000000}}
                                                     : cgm::RealVdcCoordinate{0.875});
            checkRealCoordinate(corners[1].y, binary ? cgm::RealVdcCoordinate{cgm::FixedPointReal{0, 0x20000000}}
                                                     : cgm::RealVdcCoordinate{0.125});
        }
        else
        {
            const cgm::IntegerVdcRectangle &corners = std::get<cgm::IntegerVdcRectangle>(*rectangle);
            checkPoint(corners[0], 7, 6);
            checkPoint(corners[1], 2, 1);
        }
    }
}

TEST_CASE("Each picture body starts with the standard clipping defaults", "[reader][vdc]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string commands = binary
        ? binaryPicturePrefix + "\x30\xa8\x00\x01\x00\x01\x00\x02\x00\x02\x30\xc2\x00\x00"s
            + binaryEndPicture + binaryPicture + binaryBody
        : clearPicturePrefix + "CLIPRECT 1,1 2,2; CLIP OFF;" + clearEndPicture + clearPicture + clearBody;
    std::istringstream stream(commands);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 4);

    const cgm::Element first = reader->next().value();
    readElements(*reader, 1);
    const cgm::Element off = reader->next().value();
    readElements(*reader, 2);
    const cgm::Element second = reader->next().value();

    CHECK_FALSE(std::get<cgm::ClipIndicator>(off).enabled);
    for (const cgm::Element *element : {&first, &second})
    {
        const cgm::BeginPictureBody &body = std::get<cgm::BeginPictureBody>(*element);
        CHECK(body.clippingEnabled);
        const cgm::IntegerVdcRectangle &corners = std::get<cgm::IntegerVdcRectangle>(body.clipRectangle);
        checkPoint(corners[0], 0, 0);
        checkPoint(corners[1], 32767, 32767);
    }
}

TEST_CASE("Readers reject malformed rectangle and clip indicator operands", "[reader][vdc]")
{
    const auto fixture = GENERATE(table<cgm::Encoding, std::string>({
        {cgm::Encoding::Binary, "\x30\xa4\x00\x00\x00\x00"s},
        {cgm::Encoding::Binary, "\x30\xc2\x00\x02"s},
        {cgm::Encoding::ClearText, "CLIPRECT (0,0) (1,1) (2,2);"},
        {cgm::Encoding::ClearText, "CLIP MAYBE;"}
    }));
    const cgm::Encoding encoding = std::get<0>(fixture);
    const std::string &prefix = encoding == cgm::Encoding::Binary ? binaryPicturePrefix : clearPicturePrefix;
    std::istringstream stream(prefix + std::get<1>(fixture));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}


TEST_CASE("Real VDC rectangles, markers and polygons round trip in both encodings", "[reader][vdc]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const std::vector<cgm::RealVdcPoint> vertices{{0.25, 0.75}, {0.125, 0.25}, {0.75, 0.125}};
    std::ostringstream bytes;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(bytes, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(1);
    writer->vdcType(cgm::VdcType::Real);
    writer->metafileElementList({{0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 1}, {1, 3}, {1, 11},
        {2, 6}, {3, 5}, {4, 3}, {4, 7}});
    writer->beginPicture("p");
    writer->vdcExtentReal(vertices[0], vertices[1]);
    writer->beginPictureBody();
    writer->clipRectangleReal(vertices[0], vertices[1]);
    writer->polymarkerReal({vertices[2]});
    writer->polygonReal(vertices);
    writer->endPicture();
    writer->endMetafile();

    std::istringstream stream(bytes.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);
    const cgm::Element extent = reader->next().value();
    readElements(*reader, 1);
    const cgm::Element clip = reader->next().value();
    const cgm::Element marker = reader->next().value();
    const cgm::Element polygon = reader->next().value();

    const cgm::RealVdcRectangle &extentCorners = std::get<cgm::RealVdcRectangle>(std::get<cgm::VdcExtent>(extent).corners);
    const cgm::RealVdcRectangle &clipCorners = std::get<cgm::RealVdcRectangle>(std::get<cgm::ClipRectangle>(clip).corners);
    const std::vector<cgm::RealVdcPoint> &markerPoints =
        std::get<std::vector<cgm::RealVdcPoint>>(std::get<cgm::Polymarker>(marker).points);
    const std::vector<cgm::RealVdcPoint> &polygonPoints =
        std::get<std::vector<cgm::RealVdcPoint>>(std::get<cgm::Polygon>(polygon).points);
    REQUIRE(markerPoints.size() == 1);
    REQUIRE(polygonPoints.size() == vertices.size());
    checkRealCoordinate(extentCorners[0].x, polygonPoints[0].x);
    checkRealCoordinate(clipCorners[1].y, polygonPoints[1].y);
    checkRealCoordinate(markerPoints[0].x, polygonPoints[2].x);
    readElements(*reader, 2);
    CHECK_FALSE(reader->next());
}

TEST_CASE("Binary payload limits fail before consuming an oversized partition", "[reader]")
{
    std::istringstream stream("\x00\x1f\x80\x03" "abc\x00\x03" "def"s);
    stream.exceptions(std::ios::badbit | std::ios::failbit);
    cgm::ReadLimits limits;
    limits.elementBytes = 4;
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary, limits);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::LimitExceeded);
    CHECK(error.location.offset == 9);
    REQUIRE(error.element.has_value());
    CHECK(error.element->elementClass == 0);
    CHECK(error.element->elementId == 0);
    CHECK(stream.peek() == 'd');
}

TEST_CASE("Clear-text limits remain terminal with stream exceptions enabled", "[reader]")
{
    std::istringstream stream("BEGMF 'm';\r\nMFDESC 'a long description';");
    stream.exceptions(std::ios::badbit | std::ios::failbit | std::ios::eofbit);
    cgm::ReadLimits limits;
    limits.elementBytes = 14;
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::ClearText, limits);
    readElements(*reader, 1);

    const cgm::ReadError error = readFailure(*reader);
    stream.clear();
    const cgm::ReadError repeated = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::LimitExceeded);
    CHECK(error.location.line == 2);
    CHECK(error.location.column == 15);
    REQUIRE(error.element.has_value());
    CHECK(error.element->elementId == 2);
    CHECK(repeated.location.offset == error.location.offset);
    CHECK(repeated.kind == error.kind);
}

TEST_CASE("Binary defaults errors give the nested command's physical position", "[reader]")
{
    const bool partitioned = GENERATE(false, true);
    const std::string prefix = cgm_test::binaryMinimalDescriptor();
    const std::string defaults = partitioned ? "\x11\x9f\x80\x02\x40\x20\x00\x02\x00\x00"s : "\x11\x84\x40\x20\x00\x00"s;
    std::istringstream stream(prefix + defaults);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);
    readElements(*reader, 3);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
    CHECK(error.location.offset == prefix.size() + (partitioned ? 8 : 4));
    REQUIRE(error.element.has_value());
    CHECK(error.element->elementClass == 4);
    CHECK(error.element->elementId == 1);
}
