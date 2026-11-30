#include "ReaderFixture.h"

#include <sstream>

using namespace cgm_test;

namespace
{
struct ScopeInput
{
    ScopeInput(bool binary, const std::string &commands, int version = 2, bool picture = true)
        : stream(document(binary, commands, version, picture)),
          reader(cgm::createReader(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText))
    {
        readElements(*reader, picture ? 5 : 3);
    }

    std::istringstream stream;
    std::unique_ptr<cgm::MetafileReader> reader;

private:
    static std::string document(bool binary, const std::string &commands, int version, bool picture)
    {
        if (binary)
        {
            std::string descriptor = binaryMinimalDescriptor();
            descriptor[7] = static_cast<char>(version);
            return descriptor + (picture ? binaryFirstPictureBody() : "") + commands;
        }
        return "BEGMF ''; MFVERSION " + std::to_string(version) + "; MFELEMLIST '';"
            + (picture ? clearFirstPictureBody() : "") + commands;
    }
};
}

TEST_CASE("Figures read multiple regions and restore the picture body", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary
        ? "\x01\x00\x40\x28\x00\x01\x00\x02\x00\x03\x00\x04\x42\xa0\x31\x40\x31\x40\x01\x20"
          "\x40\x64\x00\x01\x00\x02"s
        : "BEGFIGURE; LINE 1,2 3,4; CONNEDGE; NEWREGION; NEWREGION; ENDFIGURE; MARKER 1,2;");

    CHECK(std::holds_alternative<cgm::BeginFigure>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::IntegerPolyline>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::ConnectingEdge>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::NewRegion>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::NewRegion>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::EndFigure>(*input.reader->next()));
    CHECK(std::holds_alternative<cgm::Polymarker>(*input.reader->next()));
}

TEST_CASE("Invalid commands fail inside an open figure", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    ScopeInput input(binary, binary ? "\x01\x00\x00\xa0"s : "BEGFIGURE; ENDPIC;");
    readElements(*input.reader, 1);

    const cgm::ReadError error = readFailure(*input.reader);

    CHECK(error.kind == cgm::ReadErrorKind::Malformed);
}

TEST_CASE("A figure round trips its scope", "[scopes]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->beginMetafile("m");
    writer->metafileVersion(2);
    writer->metafileElementList(std::vector<cgm::ElementId>{});
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->beginFigure();
    writer->newRegion();
    writer->endFigure();
    std::istringstream stream(output.str());
    const std::unique_ptr<cgm::MetafileReader> reader =
        cgm::createReader(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    readElements(*reader, 5);

    const cgm::Element begin = *reader->next();
    const cgm::Element region = *reader->next();
    const cgm::Element end = *reader->next();

    CHECK(std::holds_alternative<cgm::BeginFigure>(begin));
    CHECK(std::holds_alternative<cgm::NewRegion>(region));
    CHECK(std::holds_alternative<cgm::EndFigure>(end));
}
