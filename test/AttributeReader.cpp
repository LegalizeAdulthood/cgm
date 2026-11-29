#include "ReaderFixture.h"
#include "WriterFixture.h"

#include <sstream>

using namespace cgm_test;

namespace
{
class AttributeInput
{
public:
    AttributeInput(cgm::Encoding encoding, std::string body, std::string descriptor = {},
        std::string picture = {}, int descriptorCount = 0, int pictureCount = 0)
        : stream(document(encoding, std::move(body), descriptor, picture)),
          reader(cgm::createReader(stream, encoding))
    {
        readElements(*reader, 5 + descriptorCount + pictureCount);
    }

    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader;

private:
    static std::string document(cgm::Encoding encoding, std::string body,
        const std::string &descriptor, const std::string &picture)
    {
        if (encoding == cgm::Encoding::Binary)
            return binaryMinimalDescriptor() + descriptor + "\x00\x62\x01p"s + picture + "\x00\x80"s + body;
        return clearMinimalDescriptor() + descriptor + "BEGPIC 'p';" + picture + "BEGPICBODY;" + body;
    }
};
}

TEST_CASE("Fill reference points read a single VDC point", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    AttributeInput input(encoding, binary ? "\x53\xe4\xff\xfe\x00\x03"s : "FILLREFPT (-2,3);");

    const cgm::FillReferencePoint reference = std::get<cgm::FillReferencePoint>(*input.reader->next());

    const cgm::Point<std::int64_t> point = std::get<cgm::Point<std::int64_t>>(reference.point);
    CHECK(point.x == -2);
    CHECK(point.y == 3);
}

TEST_CASE("Pattern size reads signed components in height and width order", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    AttributeInput input(encoding, binary ? "\x54\x28\xff\xfe\x00\x03\x00\x04\xff\xfb"s : "PATSIZE -2 3 4 -5;");

    const cgm::PatternSize size = std::get<cgm::PatternSize>(*input.reader->next());

    CHECK(std::get<cgm::Point<std::int64_t>>(size.height).x == -2);
    CHECK(std::get<cgm::Point<std::int64_t>>(size.height).y == 3);
    CHECK(std::get<cgm::Point<std::int64_t>>(size.width).x == 4);
    CHECK(std::get<cgm::Point<std::int64_t>>(size.width).y == -5);
}

TEST_CASE("Real fill geometry round trips with real VDC operands", "[attributes]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool binary = encoding == cgm::Encoding::Binary;
    std::ostringstream output;
    std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->vdcType(cgm::VdcType::Real);
    const std::string descriptor = output.str();
    output.str("");
    writer->fillReferencePointReal({0.125, 0.25});
    writer->patternSizeReal({0.25, 0.5}, {0.75, 1.0});
    AttributeInput input(encoding, output.str(), descriptor, {}, 1);

    const cgm::FillReferencePoint reference = std::get<cgm::FillReferencePoint>(*input.reader->next());
    const cgm::PatternSize size = std::get<cgm::PatternSize>(*input.reader->next());

    const auto checkCoordinate = [binary](const cgm::RealVdcCoordinate &operand, double expected) {
        if (binary)
        {
            const cgm::FixedPointReal value = std::get<cgm::FixedPointReal>(operand);
            CHECK(value.whole + value.fraction / 4294967296.0 == expected);
        }
        else
            CHECK(std::get<double>(operand) == expected);
    };
    checkCoordinate(std::get<cgm::RealVdcPoint>(reference.point).x, 0.125);
    checkCoordinate(std::get<cgm::RealVdcPoint>(reference.point).y, 0.25);
    checkCoordinate(std::get<cgm::RealVdcPoint>(size.height).x, 0.25);
    checkCoordinate(std::get<cgm::RealVdcPoint>(size.height).y, 0.5);
    checkCoordinate(std::get<cgm::RealVdcPoint>(size.width).x, 0.75);
    checkCoordinate(std::get<cgm::RealVdcPoint>(size.width).y, 1.0);
}
