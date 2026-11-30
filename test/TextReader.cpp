#include "ReaderFixture.h"

#include <sstream>
#include <string_view>

using namespace std::string_literals;
using cgm_test::binaryMinimalDescriptor;
using cgm_test::clearMinimalDescriptor;
using cgm_test::binaryFirstPictureBody;
using cgm_test::clearFirstPictureBody;
using cgm_test::readElements;
using cgm_test::readFailure;

TEST_CASE("Readers preserve TEXT finality, integer position and embedded bytes", "[reader][text]")
{
    const bool binary = GENERATE(false, true);
    const bool final = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string command = binary
        ? "\x40\x8a\xff\xfd\x00\x04\x00"s + static_cast<char>(final) + "\x03" "a\0z"s
        : "TEXT (-3,4), "s + (final ? "FINAL" : "NOTFINAL") + "\"a\"\"\nz\";";
    std::istringstream stream((binary ? binaryMinimalDescriptor() + binaryFirstPictureBody() : clearMinimalDescriptor() + clearFirstPictureBody())
        + command);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::Element element = reader->next().value();

    const cgm::TextElement &text = std::get<cgm::TextElement>(element);
    const cgm::Point<std::int64_t> &position = std::get<cgm::Point<std::int64_t>>(text.position);
    CHECK(position.x == -3);
    CHECK(position.y == 4);
    CHECK(text.flag == (final ? cgm::TextFlag::Final : cgm::TextFlag::NotFinal));
    CHECK(text.text == (binary ? "a\0z"s : "a\"\nz"s));
}

TEST_CASE("Readers reject malformed TEXT operands", "[reader][text]")
{
    const auto fixture = GENERATE(table<cgm::Encoding, std::string>({
        {cgm::Encoding::Binary, "\x40\x88\x00\x00\x00\x00\x00\x02\x01x"s},
        {cgm::Encoding::Binary, "\x40\x88\x00\x00\x00\x00\x00\x01\x03x"s},
        {cgm::Encoding::Binary, "\x40\x88\x00\x00\x00\x00\x00\x01\x00x"s},
        {cgm::Encoding::ClearText, "TEXT (1,2,3) FINAL 'x';"},
        {cgm::Encoding::ClearText, "TEXT (1,2) INVALID 'x';"},
        {cgm::Encoding::ClearText, "TEXT 1,2 FINAL;"}
    }));
    const cgm::Encoding encoding = std::get<0>(fixture);
    std::istringstream stream((encoding == cgm::Encoding::Binary ? binaryMinimalDescriptor() + binaryFirstPictureBody()
                                                                 : clearMinimalDescriptor() + clearFirstPictureBody())
        + std::get<1>(fixture));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("Length-aware integer TEXT round trips in both encodings", "[reader][text]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string payload = binary ? "\0tailextra"s : "\"\ntail extra"s;
    const std::string_view bytes = std::string_view{payload}.substr(0, binary ? 5 : 6);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(1);
    writer->metafileElementList({{4, 4}});
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->text({4, -2}, cgm::TextFlag::Final, bytes);
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::Element element = reader->next().value();

    CHECK(std::get<cgm::TextElement>(element).text == bytes);
    readElements(*reader, 2);
    CHECK_FALSE(reader->next());
}

TEST_CASE("Restricted text keeps both limits before its position", "[reader][text]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string command = binary
        ? "\x40\xac\x00\x07\x00\x09\xff\xfe\x00\x04\x00\x01\x01" "a"s
        : "RESTRTEXT 7, 9, (-2,4), FINAL 'a';";
    std::istringstream stream((binary ? binaryMinimalDescriptor() + binaryFirstPictureBody()
        : clearMinimalDescriptor() + clearFirstPictureBody()) + command);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5);

    const cgm::RestrictedText text = std::get<cgm::RestrictedText>(*reader->next());

    CHECK(std::get<std::int64_t>(text.width) == 7);
    CHECK(std::get<std::int64_t>(text.height) == 9);
    CHECK(std::get<cgm::Point<std::int64_t>>(text.position).x == -2);
    CHECK(std::get<cgm::Point<std::int64_t>>(text.position).y == 4);
    CHECK(text.flag == cgm::TextFlag::Final);
    CHECK(text.text == "a");
}

TEST_CASE("Text continuation preserves piece bytes across a permitted attribute", "[reader][text]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string payload = "a\0b"s;
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->restrictedText(5, 6, {1, 2}, cgm::TextFlag::NotFinal, "");
    writer->textFontIndex(1);
    writer->appendText(cgm::TextFlag::Final, payload);
    writer->lineType(2);
    std::istringstream stream((binary ? binaryMinimalDescriptor() + binaryFirstPictureBody()
        : clearMinimalDescriptor() + clearFirstPictureBody()) + output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 7);

    const cgm::AppendText piece = std::get<cgm::AppendText>(*reader->next());

    CHECK(piece.flag == cgm::TextFlag::Final);
    CHECK(piece.text == payload);
    CHECK(std::holds_alternative<cgm::TypeAttribute>(*reader->next()));
}

TEST_CASE("Readers reject illegal text continuation transitions", "[reader][text]")
{
    using Case = std::tuple<std::string, std::string, int>;
    const Case sample = GENERATE(values<Case>({
        {"\x40\xc4\x00\x01\x01" "a"s, "APNDTEXT FINAL 'a';", 0},
        {"\x40\x87\x00\x00\x00\x00\x00\x00\x00\x00\x00\xa0"s, "TEXT 0,0 NOTFINAL ''; ENDPIC;", 1},
        {"\x40\x87\x00\x00\x00\x00\x00\x00\x00\x00\x40\xc4\x00\x02\x01" "a"s,
            "TEXT 0,0 NOTFINAL ''; APNDTEXT WRONG 'a';", 1}}));
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::istringstream stream(binary ? binaryMinimalDescriptor() + binaryFirstPictureBody() + std::get<0>(sample)
        : clearMinimalDescriptor() + clearFirstPictureBody() + std::get<1>(sample));
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 5 + std::get<2>(sample));

    const cgm::ReadError error = readFailure(*reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}
