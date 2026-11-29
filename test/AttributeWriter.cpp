#include "WriterFixture.h"

#include <catch2/catch.hpp>

using namespace std::string_literals;

TEST_CASE("Fill reference points use the active VDC type", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool real = GENERATE(false, true);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    if (real)
        writer->vdcType(cgm::VdcType::Real);
    output.str("");

    if (real)
        writer->fillReferencePointReal({0.25, 0.5});
    else
        writer->fillReferencePoint({-2, 3});

    if (encoding == cgm::Encoding::Binary)
        CHECK(output.str() == (real ? "\x53\xe8\x00\x00\x40\x00\x00\x00\x80\x00"s : "\x53\xe4\xff\xfe\x00\x03"s));
    else
        CHECK(output.str() == (real ? "FillRefPt 0.25,0.5;\n" : "FillRefPt -2,3;\n"));
}

TEST_CASE("Pattern size writes the height vector before the width vector", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool real = GENERATE(false, true);
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    if (real)
        writer->vdcType(cgm::VdcType::Real);
    output.str("");

    if (real)
        writer->patternSizeReal({0.25, 0.5}, {0.75, 1.0});
    else
        writer->patternSize({-2, 3}, {4, -5});

    if (encoding == cgm::Encoding::Binary)
    {
        CHECK(output.str() == (real
            ? "\x54\x30\x00\x00\x40\x00\x00\x00\x80\x00\x00\x00\xc0\x00\x00\x01\x00\x00"s
            : "\x54\x28\xff\xfe\x00\x03\x00\x04\xff\xfb"s));
    }
    else
        CHECK(output.str() == (real ? "PatSize 0.25,0.5 0.75,1;\n" : "PatSize -2,3 4,-5;\n"));
}
