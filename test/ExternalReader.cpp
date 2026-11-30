#include "ReaderFixture.h"

#include <sstream>

using namespace cgm_test;

namespace
{
struct RecordInput
{
    RecordInput(cgm::Encoding encoding, const std::string &commands, bool picture = false)
        : stream(document(encoding, commands, picture)), reader(cgm::createReader(stream, encoding))
    {
        readElements(*reader, picture ? 5 : 3);
    }

    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader;

private:
    static std::string document(cgm::Encoding encoding, const std::string &commands, bool picture)
    {
        if (encoding == cgm::Encoding::Binary)
            return binaryMinimalDescriptor() + (picture ? binaryFirstPictureBody() : "") + commands;
        return clearMinimalDescriptor() + (picture ? clearFirstPictureBody() : "") + commands;
    }
};
}

TEST_CASE("External record readers retain identifiers and opaque bytes", "[records]")
{
    const bool binary = GENERATE(false, true);
    const bool escape = GENERATE(false, true);
    const bool empty = GENERATE(false, true);
    const std::string bytes = empty ? ""s : "Q\0'"s;
    const std::string header = std::string(1, escape ? '\x60' : '\x70')
        + static_cast<char>((escape ? 0x20 : 0x40) + (empty ? 3 : 6));
    const std::string command = binary
        ? header + "\xff\xf9"s + (empty ? "\x00\x00"s : "\x03" "Q\0'"s)
        : (escape ? "ESCAPE -7,"s : "APPLDATA -7,"s) + (empty ? "'';"s : "'Q\0''';"s);
    RecordInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, command);

    const cgm::Element event = *input.reader->next();

    if (escape)
    {
        const cgm::EscapeRecord &value = std::get<cgm::EscapeRecord>(event);
        CHECK(value.identifier == -7);
        CHECK(value.record == bytes);
    }
    else
    {
        const cgm::ApplicationData &value = std::get<cgm::ApplicationData>(event);
        CHECK(value.identifier == -7);
        CHECK(value.record == bytes);
    }
}

TEST_CASE("Message readers retain the action flag as data", "[records]")
{
    const bool binary = GENERATE(false, true);
    const bool action = GENERATE(false, true);
    const std::string command = binary
        ? "\x70\x25\x00"s + static_cast<char>(action) + "\x02go\x00"s
        : (action ? "MESSAGE ACTION 'go';" : "MESSAGE NOACTION 'go';");
    RecordInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, command);

    const cgm::MetafileMessage message = std::get<cgm::MetafileMessage>(*input.reader->next());

    CHECK(message.action == (action ? cgm::MessageAction::Action : cgm::MessageAction::NoAction));
    CHECK(message.text == "go");
}

TEST_CASE("An escape round trips inside a continuing text sequence", "[records]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->text({1, 2}, cgm::TextFlag::NotFinal, "a");
    writer->escape(-1, "x\0y"s);
    writer->appendText(cgm::TextFlag::Final, "b");
    RecordInput input(encoding, output.str(), true);
    readElements(*input.reader, 1);

    const cgm::EscapeRecord escape = std::get<cgm::EscapeRecord>(*input.reader->next());

    CHECK(escape.identifier == -1);
    CHECK(escape.record == "x\0y"s);
    CHECK(std::get<cgm::AppendText>(*input.reader->next()).flag == cgm::TextFlag::Final);
}

TEST_CASE("Application records can appear in metafile defaults", "[records]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(1);
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    writer->metafileDefaultsReplacement([](cgm::MetafileWriter &defaults) {
        defaults.applicationData(3, "");
    });
    writer->endMetafile();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 3);

    const cgm::MetafileDefaultsReplacement defaults = std::get<cgm::MetafileDefaultsReplacement>(*reader->next());

    REQUIRE(defaults.payload->elements.size() == 1);
    const cgm::ApplicationData &data = std::get<cgm::ApplicationData>(defaults.payload->elements.front());
    CHECK(data.identifier == 3);
    CHECK(data.record.empty());
}

TEST_CASE("GDP readers retain the point list and the opaque record", "[records]")
{
    const bool binary = GENERATE(false, true);
    const std::string command = binary
        ? "\x41\x50\xff\xf9\x00\x02\x00\x01\xff\xfe\x00\x03\x00\x04\x03" "x\0y"s
        : "GDP -7, (1,-2), 3,4, 'x\0y';"s;
    RecordInput input(binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText, command, true);

    const cgm::GeneralizedDrawingPrimitive primitive = std::get<cgm::GeneralizedDrawingPrimitive>(*input.reader->next());

    CHECK(primitive.identifier == -7);
    const std::vector<cgm::Point<std::int64_t>> &points =
        std::get<std::vector<cgm::Point<std::int64_t>>>(primitive.points);
    REQUIRE(points.size() == 2);
    CHECK(points[0].y == -2);
    CHECK(points[1].x == 3);
    CHECK(primitive.record == "x\0y"s);
}

TEST_CASE("Binary GDP rejects invalid counts before reading the opaque record", "[records]")
{
    const std::string count = GENERATE("\xff\xff"s, "\x00\x02"s);
    RecordInput input(cgm::Encoding::Binary, "\x41\x49\xff\xf9"s + count + "\x00\x01\x00\x02\x00\x00"s, true);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("A real VDC generalized primitive round trips its record", "[records]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(output, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(1);
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    writer->vdcType(cgm::VdcType::Real);
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->generalizedDrawingPrimitiveReal(-2, {{0.25, 0.5}}, "\"z\0"s);
    writer->endPicture();
    writer->endMetafile();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, encoding);
    readElements(*reader, 6);

    const cgm::GeneralizedDrawingPrimitive primitive = std::get<cgm::GeneralizedDrawingPrimitive>(*reader->next());

    CHECK(primitive.identifier == -2);
    CHECK(primitive.record == "\"z\0"s);
    const std::vector<cgm::RealVdcPoint> &points = std::get<std::vector<cgm::RealVdcPoint>>(primitive.points);
    REQUIRE(points.size() == 1);
    if (encoding == cgm::Encoding::Binary)
        CHECK(std::get<cgm::FixedPointReal>(points.front().x).fraction == 0x40000000);
    else
        CHECK(std::get<double>(points.front().x) == 0.25);
}
