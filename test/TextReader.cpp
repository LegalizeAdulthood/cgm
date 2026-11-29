#include "ReaderFixture.h"

#include <sstream>
#include <string_view>

using namespace std::string_literals;
using cgm_test::binaryBegin;
using cgm_test::clearBegin;
using cgm_test::readElements;
using cgm_test::readFailure;

namespace
{

const std::string binaryTextDescriptor = binaryBegin + "\x10\x22\x00\x01\x11\x62\x00\x00"s;
const std::string binaryTextPicture = "\x00\x62\x01p\x00\x80"s;
const std::string clearTextDescriptor = clearBegin + "MFVERSION 1; MFELEMLIST '';";
const std::string clearTextPicture = "BEGPIC 'p'; BEGPICBODY;";

}

TEST_CASE("Readers preserve TEXT finality, integer position and embedded bytes", "[reader][text]")
{
    const bool binary = GENERATE(false, true);
    const bool final = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string command = binary
        ? "\x40\x8a\xff\xfd\x00\x04\x00"s + static_cast<char>(final) + "\x03" "a\0z"s
        : "TEXT (-3,4), "s + (final ? "FINAL" : "NOTFINAL") + "\"a\"\"\nz\";";
    std::istringstream stream((binary ? binaryTextDescriptor + binaryTextPicture : clearTextDescriptor + clearTextPicture)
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
    std::istringstream stream((encoding == cgm::Encoding::Binary ? binaryTextDescriptor + binaryTextPicture
                                                                 : clearTextDescriptor + clearTextPicture)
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

// Text reader tests
