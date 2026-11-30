#include "WriterFixture.h"

#include <catch2/catch.hpp>

using namespace std::string_literals;

TEST_CASE("Restricted text precedes its position with the VDC limits", "[continued-text]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);

    writer->restrictedText(7, 9, {-2, 4}, cgm::TextFlag::Final, "a");

    CHECK(output.str() == (encoding == cgm::Encoding::Binary
        ? "\x40\xac\x00\x07\x00\x09\xff\xfe\x00\x04\x00\x01\x01" "a"s
        : "RestrText 7 9 -2,4 Final \"a\";\n"));
}

TEST_CASE("An append follows a permitted text attribute and final closes the run", "[continued-text]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->text({0, 0}, cgm::TextFlag::NotFinal, "a");
    writer->textFontIndex(1);
    output.str("");

    writer->appendText(cgm::TextFlag::Final, "b");
    writer->lineType(2);

    CHECK(output.str() == (encoding == cgm::Encoding::Binary
        ? "\x40\xc4\x00\x01\x01" "b" "\x50\x42\x00\x02"s
        : "ApndText Final \"b\";\nLineType 2;\n"));
}

TEST_CASE("An open text run rejects a line attribute without writing", "[continued-text]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->text({0, 0}, cgm::TextFlag::NotFinal, "");
    const std::string prefix = output.str();

    CHECK_THROWS_AS(writer->lineType(1), std::logic_error);

    CHECK(output.str() == prefix);
}

TEST_CASE("An append requires an active text run", "[continued-text]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);

    CHECK_THROWS_AS(writer->appendText(cgm::TextFlag::Final, "a"), std::logic_error);

    CHECK(output.str().empty());
}

TEST_CASE("Text alignment uses the declared general real width for both offsets", "[continued-text]")
{
    WriterFixture<cgm::Encoding::Binary> fixture;
    fixture.writer->realPrecisionBinary(cgm::RealPrecision::Floating, 12, 52);
    fixture.stream.str("");

    fixture.writer->textAlignment(cgm::HorizAlign::Continuous, cgm::VertAlign::Continuous,
        cgm::FloatingPointReal{0.25}, cgm::FloatingPointReal{0.75});

    CHECK(fixture.stream.str() == "\x52\x54\x00\x04\x00\x06"
        "\x3f\xd0\x00\x00\x00\x00\x00\x00\x3f\xe8\x00\x00\x00\x00\x00\x00"s);
}
