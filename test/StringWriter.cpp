#include "WriterFixture.h"

#include <catch2/catch.hpp>
#include <sstream>
#include <string_view>

using namespace std::string_literals;

TEST_CASE("Writers respect the supplied lengths of fixed strings", "[strings]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);

    writer->beginMetafile(std::string_view{"metaTAIL", 4});
    writer->metafileVersion(1);
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    writer->metafileDescription(std::string_view{"descTAIL", 4});
    writer->beginPicture(std::string_view{"picTAIL", 3});

    const std::string expected = binary
        ? "\x00\x25\x04meta\0\x10\x22\x00\x01\x11\x62\x00\x00"
          "\x10\x45\x04" "desc\0\x00\x64\x03pic"s
        : "BegMF \"meta\";\nMFVersion 1;\nMFElemList \"\";\nMFDesc \"desc\";\nBegPic \"pic\";\n"s;
    CHECK(stream.str() == expected);
}

TEST_CASE("Length-aware TEXT writes embedded binary or quoted bytes", "[strings]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    const std::string bytes = binary ? "A\0Ztail"s : "A\"\nZtail"s;

    writer->text({1, 2}, cgm::TextFlag::Final, std::string_view{bytes}.substr(0, binary ? 3 : 4));

    const std::string expected = binary
        ? "\x40\x8a\x00\x01\x00\x02\x00\x01\x03" "A\0Z"s
        : "Text 1,2 Final \"A\"\"\nZ\";\n";
    CHECK(stream.str() == expected);
}

// String writer tests
