#include "WriterFixture.h"

#include <catch2/catch.hpp>
#include <sstream>

using namespace std::string_literals;

namespace
{

void beginDefaultsMetafile(cgm::MetafileWriter &writer)
{
    writer.beginMetafile("m");
    writer.metafileVersion(2);
    writer.metafileElementList({{1, 12}, {2, 3}, {5, 3}});
}

class ForwardOutput : public std::stringbuf
{
    pos_type seekoff(off_type, std::ios::seekdir, std::ios::openmode) override { return pos_type(off_type(-1)); }
    pos_type seekpos(pos_type, std::ios::openmode) override { return pos_type(off_type(-1)); }
};

}

TEST_CASE("Default size modes are inherited independently by successive pictures", "[defaults]")
{
    const bool binary = GENERATE(false, true);
    ForwardOutput buffer;
    std::ostream output(&buffer);
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    beginDefaultsMetafile(*writer);
    const std::string prefix = buffer.str();

    writer->metafileDefaultsReplacement([](cgm::MetafileWriter &defaults) {
        defaults.lineWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    });
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->lineWidthSpecificationMode(cgm::SpecificationMode::Scaled);
    writer->lineWidth(0.5f);
    writer->endPicture();
    writer->beginPicture("q");
    writer->beginPictureBody();
    writer->lineWidth(9);

    const std::string expected = binary
        ? "\x11\x84\x20\x62\x00\x00\x00\x62\x01p\x00\x80\x20\x62\x00\x01\x50\x64\x00\x00\x80\x00"
          "\x00\xa0\x00\x62\x01q\x00\x80\x50\x62\x00\x09"s
        : "BegMFDefaults;\nLineWidthMode Abs;\nEndMFDefaults;\nBegPic \"p\";\nBegPicBody;\n"
          "LineWidthMode Scaled;\nLineWidth 0.5;\nEndPic;\nBegPic \"q\";\nBegPicBody;\nLineWidth 9;\n"s;
    CHECK(buffer.str() == prefix + expected);
}

TEST_CASE("Invalid nested defaults emit no scope and roll back encoding state", "[defaults]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    beginDefaultsMetafile(*writer);
    const std::string prefix = output.str();

    CHECK_THROWS_AS(writer->metafileDefaultsReplacement([](cgm::MetafileWriter &defaults) {
        defaults.lineWidthSpecificationMode(cgm::SpecificationMode::Absolute);
        defaults.polyline({{0, 0}, {1, 1}});
    }), std::logic_error);

    CHECK(output.str() == prefix);
    writer->beginPicture("p");
    writer->beginPictureBody();
    CHECK_NOTHROW(writer->lineWidth(0.5f));
}

TEST_CASE("Binary defaults frame nested data within bounded partitions", "[defaults]")
{
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, cgm::Encoding::Binary);
    beginDefaultsMetafile(*writer);
    const std::string prefix = output.str();
    const std::string width = "\x50\x64\x00\x00\x80\x00"s;
    std::string payload;
    for (int i = 0; i < 1710; ++i)
        payload += width;

    writer->metafileDefaultsReplacement([](cgm::MetafileWriter &defaults) {
        for (int i = 0; i < 1710; ++i)
            defaults.lineWidth(0.5f);
    });

    CHECK(output.str() == prefix + "\x11\x9f\xa8\x00"s + payload.substr(0, 10240) + "\x00\x14"s
        + payload.substr(10240));
}
