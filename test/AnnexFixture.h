#pragma once

#include <string>

namespace cgm_test
{

// ISO/IEC 8632-3 Annex B.1 through B.3 with the required descriptors
// and closing delimiters.
inline std::string binaryAnnexMetafile()
{
    using namespace std::string_literals;
    return "\x00\x2a\x09" "Example 1"
        "\x10\x22\x00\x01\x11\x66\x00\x01\x00\x04\x00\x01"
        "\x00\x65\x04" "Test" "\x00\x00\x80"
        "\x40\x30\x00\x00\x00\x02\x00\x01\x00\x03\x00\x02\x00\x01\x00\x00\x00\x02"
        "\x00\xa0\x00\x40"s;
}

}
