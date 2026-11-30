#include "WriterFixture.h"

#include <catch2/catch.hpp>

using namespace std::string_literals;

TEST_CASE("Identified external records preserve the supplied byte length", "[records]")
{
    const bool binary = GENERATE(false, true);
    const bool escape = GENERATE(false, true);
    const bool empty = GENERATE(false, true);
    const std::string source = "A\0\"suffix"s;
    const std::string_view record(source.data(), empty ? 0 : 3);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);

    if (escape)
        writer->escape(-7, record);
    else
        writer->applicationData(-7, record);

    if (binary)
    {
        const std::string header = std::string(1, escape ? '\x60' : '\x70')
            + static_cast<char>((escape ? 0x20 : 0x40) + (empty ? 3 : 6));
        CHECK(output.str() == header + "\xff\xf9"s + (empty ? "\x00\x00"s : "\x03" "A\0\""s));
    }
    else
        CHECK(output.str() == (escape ? "Escape -7 "s : "ApplData -7 "s)
            + (empty ? "\"\";\n"s : "\"A\0\"\"\";\n"s));
}

TEST_CASE("Messages encode their action flag before the text", "[records]")
{
    const bool binary = GENERATE(false, true);
    const bool action = GENERATE(false, true);
    std::ostringstream output;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(output, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);

    writer->message(action ? cgm::MessageAction::Action : cgm::MessageAction::NoAction, "go");

    if (binary)
        CHECK(output.str() == "\x70\x25\x00"s + static_cast<char>(action) + "\x02go\x00"s);
    else
        CHECK(output.str() == (action ? "Message Action \"go\";\n" : "Message NoAction \"go\";\n"));
}
