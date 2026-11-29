#include <cgm/reader.h>

#include <catch2/catch.hpp>

#include <sstream>
#include <string>

using namespace std::string_literals;

TEST_CASE("The binary reader owns the metafile identifier", "[reader]")
{
    std::istringstream stream("\x00\x24\x03" "CGM"s);
    std::unique_ptr<cgm::MetafileReader> reader = cgm::createReader(stream, cgm::Encoding::Binary);

    const std::optional<cgm::Element> element = reader->next();
    reader.reset();

    REQUIRE(element.has_value());
    REQUIRE(std::get<cgm::BeginMetafile>(*element).identifier == "CGM");
}

TEST_CASE("The reader factory rejects an unsupported encoding without consuming input", "[reader]")
{
    std::istringstream stream("unchanged");

    CHECK_THROWS_AS(cgm::createReader(stream, cgm::Encoding::Character), cgm::ReadError);

    REQUIRE(stream.peek() == 'u');
}

// Reader tests
