#pragma once

#include <cgm/reader.h>
#include <catch2/catch.hpp>

#include <string>

namespace cgm_test
{

using namespace std::string_literals;

inline const std::string binaryBegin = "\x00\x21\x00\x00"s;
inline const std::string binaryEnd = "\x00\x40"s;
inline const std::string clearBegin = "BEGMF '';";
inline const std::string clearEnd = "ENDMF;";

inline std::string binaryMinimalDescriptor()
{
    return "\x00\x21\x00\x00\x10\x22\x00\x01\x11\x62\x00\x00"s;
}

inline std::string clearMinimalDescriptor()
{
    return "BEGMF ''; MFVERSION 1; MFELEMLIST '';";
}

inline std::string binaryFirstPictureBody()
{
    return "\x00\x62\x01p\x00\x80"s;
}

inline std::string clearFirstPictureBody()
{
    return "BEGPIC 'p'; BEGPICBODY;";
}

inline cgm::ReadError readFailure(cgm::MetafileReader &reader)
{
    try
    {
        reader.next();
    }
    catch (const cgm::ReadError &error)
    {
        return error;
    }
    FAIL("Expected a CGM read error");
    throw std::logic_error("Expected a CGM read error");
}

inline void readElements(cgm::MetafileReader &reader, int count)
{
    for (int i = 0; i < count; ++i)
        REQUIRE(reader.next().has_value());
}

}
