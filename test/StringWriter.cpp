#include "WriterFixture.h"

#include <catch2/catch.hpp>
#include <sstream>
#include <string_view>
#include <type_traits>

using cgm::MetafileWriter;
using namespace std::string_literals;

static_assert(std::is_same_v<decltype(&MetafileWriter::beginMetafile), void (MetafileWriter::*)(std::string_view)>);
static_assert(std::is_same_v<decltype(&MetafileWriter::beginPicture), void (MetafileWriter::*)(std::string_view)>);
static_assert(std::is_same_v<decltype(&MetafileWriter::metafileDescription),
    void (MetafileWriter::*)(std::string_view)>);
static_assert(std::is_same_v<decltype(&MetafileWriter::text),
    void (MetafileWriter::*)(cgm::Point<int>, cgm::TextFlag, std::string_view)>);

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

TEST_CASE("Real TEXT geometry precedes the existing finality and counted text", "[text][vdc]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->vdcType(cgm::VdcType::Real);
    if (binary)
    {
        writer->intPrecisionBinary(8);
        writer->vdcRealPrecisionBinary(cgm::RealPrecision::Floating, 12, 52);
    }
    const std::string prefix = stream.str();
    const std::string bytes = binary ? "A\0B"s : "A\"\nB"s;

    writer->textReal({0.5, 0.25}, cgm::TextFlag::Final, bytes);

    const std::string expected = binary
        ? "\x40\x96\x3f\xe0\x00\x00\x00\x00\x00\x00\x3f\xd0\x00\x00\x00\x00\x00\x00"
          "\x00\x01\x03" "A\0B"s
        : "Text 0.5,0.25 Final \"A\"\"\nB\";\n"s;
    CHECK(stream.str() == prefix + expected);
}

TEST_CASE("Writers encode real character height and the up vector before the base vector", "[text][vdc]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->vdcType(cgm::VdcType::Real);
    const std::string prefix = stream.str();

    writer->charHeightReal(cgm::FixedPointReal{0, 0x80000000});
    writer->charOrientationReal({0.125, 0.75}, {0.5, 0.25});

    const std::string expected = binary
        ? "\x51\xe4\x00\x00\x80\x00\x52\x10\x00\x00\x20\x00\x00\x00\xc0\x00\x00\x00\x80\x00"
          "\x00\x00\x40\x00"s
        : "CharHeight 0.5;\nCharOri 0.125,0.75 0.5,0.25;\n"s;
    CHECK(stream.str() == prefix + expected);
}

TEST_CASE("Writers reject text geometry that conflicts with VDC TYPE before writing", "[text][vdc]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool real = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    writer->vdcType(real ? cgm::VdcType::Real : cgm::VdcType::Integer);
    const std::string prefix = stream.str();

    if (real)
    {
        CHECK_THROWS_AS(writer->text({0, 1}, cgm::TextFlag::Final, "a"), std::logic_error);
        CHECK_THROWS_AS(writer->charHeight(1), std::logic_error);
        CHECK_THROWS_AS(writer->charOrientation(0, 1, 1, 0), std::logic_error);
    }
    else
    {
        CHECK_THROWS_AS(writer->textReal({0.0, 1.0}, cgm::TextFlag::Final, "a"), std::logic_error);
        CHECK_THROWS_AS(writer->charHeightReal(1.0), std::logic_error);
        CHECK_THROWS_AS(writer->charOrientationReal({0.0, 1.0}, {1.0, 0.0}), std::logic_error);
    }

    CHECK(stream.str() == prefix);
}
