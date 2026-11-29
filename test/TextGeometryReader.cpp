#include "ReaderFixture.h"

#include <sstream>

using namespace std::string_literals;
using cgm_test::binaryMinimalDescriptor;
using cgm_test::clearMinimalDescriptor;
using cgm_test::binaryFirstPictureBody;
using cgm_test::clearFirstPictureBody;
using cgm_test::readElements;
using cgm_test::readFailure;

TEST_CASE("TEXT readers decode real positions before the finality and string", "[reader][text]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string commands = binary ? binaryMinimalDescriptor() + "\x10\x62\x00\x01"s
        + binaryFirstPictureBody() + "\x30\x46\x00\x00\x00\x09\x00\x17"
          "\x40\x8c\x3e\x80\x00\x00\x3f\x40\x00\x00\x00\x00\x01Q"s
        : clearMinimalDescriptor() + "VDCTYPE REAL;" + clearFirstPictureBody() + "TEXT (.25,.75) NOTFINAL 'Q';";
    std::istringstream stream(commands);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, binary ? 7 : 6);

    const cgm::Element element = reader->next().value();

    const cgm::TextElement &text = std::get<cgm::TextElement>(element);
    const cgm::RealVdcPoint &point = std::get<cgm::RealVdcPoint>(text.position);
    CHECK(std::get<double>(point.x) == 0.25);
    CHECK(std::get<double>(point.y) == 0.75);
    CHECK(text.flag == cgm::TextFlag::NotFinal);
    CHECK(text.text == "Q");
}

TEST_CASE("Readers retain character height and the ordered up and base vectors", "[reader][text]")
{
    const bool binary = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    const std::string prefix = binary ? binaryMinimalDescriptor() + (real ? "\x10\x62\x00\x01"s : ""s) + binaryFirstPictureBody()
        : clearMinimalDescriptor() + (real ? "VDCTYPE REAL;"s : ""s) + clearFirstPictureBody();
    const std::string command = binary
        ? (real ? "\x51\xe4\x00\x00\xa0\x00\x52\x10\x00\x00\x20\x00\x00\x00\xe0\x00"
                  "\x00\x00\xc0\x00\x00\x00\x40\x00"s
                : "\x51\xe2\x00\x05\x52\x08\xff\xff\x00\x05\x00\x03\xff\xfc"s)
        : (real ? "CHARHEIGHT .625; CHARORI .125,.875 .75,.25;"s : "CHARHEIGHT 5; CHARORI -1,5 3,-4;"s);
    std::istringstream stream(prefix + command);
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, real ? 6 : 5);

    const cgm::Element height = reader->next().value();
    const cgm::Element orientation = reader->next().value();

    const cgm::NumericOperand &value = std::get<cgm::CharacterHeight>(height).value;
    const cgm::CharacterOrientation &vectors = std::get<cgm::CharacterOrientation>(orientation);
    if (!real)
    {
        CHECK(std::get<std::int64_t>(value) == 5);
        const cgm::Point<std::int64_t> &up = std::get<cgm::Point<std::int64_t>>(vectors.up);
        const cgm::Point<std::int64_t> &base = std::get<cgm::Point<std::int64_t>>(vectors.base);
        CHECK(up.x == -1);
        CHECK(up.y == 5);
        CHECK(base.x == 3);
        CHECK(base.y == -4);
    }
    else
    {
        const cgm::RealVdcPoint &up = std::get<cgm::RealVdcPoint>(vectors.up);
        const cgm::RealVdcPoint &base = std::get<cgm::RealVdcPoint>(vectors.base);
        if (binary)
        {
            CHECK(std::get<cgm::FixedPointReal>(value).fraction == 0xa0000000);
            CHECK(std::get<cgm::FixedPointReal>(up.x).fraction == 0x20000000);
            CHECK(std::get<cgm::FixedPointReal>(up.y).fraction == 0xe0000000);
            CHECK(std::get<cgm::FixedPointReal>(base.x).fraction == 0xc0000000);
            CHECK(std::get<cgm::FixedPointReal>(base.y).fraction == 0x40000000);
        }
        else
        {
            CHECK(std::get<double>(value) == 0.625);
            CHECK(std::get<double>(up.x) == 0.125);
            CHECK(std::get<double>(up.y) == 0.875);
            CHECK(std::get<double>(base.x) == 0.75);
            CHECK(std::get<double>(base.y) == 0.25);
        }
    }
}

TEST_CASE("Readers reject malformed character geometry", "[reader][text]")
{
    const auto fixture = GENERATE(table<cgm::Encoding, std::string>({
        {cgm::Encoding::Binary, "\x51\xe2\xff\xff"s},
        {cgm::Encoding::Binary, "\x52\x06\x00\x01\x00\x02\x00\x03"s},
        {cgm::Encoding::ClearText, "CHARHEIGHT -1;"},
        {cgm::Encoding::ClearText, "CHARORI 1,2 3;"}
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

TEST_CASE("Real text geometry round trips in both encodings", "[reader][text]")
{
    const bool binary = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream bytes;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(bytes, encoding);
    writer->beginMetafile("real");
    writer->metafileVersion(1);
    writer->metafileElementList({{1, 3}, {4, 4}, {5, 15}, {5, 16}});
    writer->vdcType(cgm::VdcType::Real);
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->charHeightReal(0.5);
    writer->charOrientationReal({0.0, 1.0}, {0.5, 0.0});
    writer->textReal({0.125, 0.25}, cgm::TextFlag::Final, "text");
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(bytes.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 6);

    const cgm::Element height = reader->next().value();
    const cgm::Element orientation = reader->next().value();
    const cgm::Element text = reader->next().value();

    CHECK(std::holds_alternative<cgm::CharacterHeight>(height));
    CHECK(std::holds_alternative<cgm::CharacterOrientation>(orientation));
    const cgm::TextElement &element = std::get<cgm::TextElement>(text);
    CHECK(element.flag == cgm::TextFlag::Final);
    CHECK(element.text == "text");
    const cgm::RealVdcPoint &point = std::get<cgm::RealVdcPoint>(element.position);
    if (binary)
        CHECK(std::get<cgm::FixedPointReal>(point.x).fraction == 0x20000000);
    else
        CHECK(std::get<double>(point.x) == 0.125);
    readElements(*reader, 2);
    CHECK_FALSE(reader->next());
}
