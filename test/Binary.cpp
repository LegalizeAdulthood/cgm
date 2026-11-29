#include "WriterFixture.h"

#include <catch2/catch.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

struct BinaryWriterFixture : WriterFixture<cgm::Encoding::Binary>
{
    void writeDescriptionAndEndMetafile(const std::string &description)
    {
        writer->metafileDescription(description.c_str());
        writer->endMetafile();
    }

    void setFixedPrecision(int width)
    {
        writer->realPrecisionBinary(cgm::RealPrecision::Fixed, width, width);
    }

    void requireOutput(const std::string &expected) const
    {
        const std::string actual = stream.str();
        REQUIRE(actual.size() == expected.size());

        const auto mismatch = std::mismatch(actual.cbegin(), actual.cend(), expected.cbegin());
        const std::size_t matchingOctets = mismatch.first - actual.cbegin();
        REQUIRE(matchingOctets == expected.size());
    }
};

constexpr int pad1 = 1;
constexpr int headerLen = 2;

template <typename T, int N>
int numOf(T (&ary)[N])
{
    return N;
}

template <typename T, size_t N>
size_t arraySize(T (&ary)[N])
{
    return N;
}

enum ElementClass
{
    Delimiter = 0,
    MetafileDescriptor = 1,
    PictureDescriptor = 2,
    Control = 3,
    Primitive = 4,
    Attribute = 5,
    Escape = 6,
    External = 7,
    Segment = 8,
    Application = 9
};

enum ElementOpCode
{
    NoOp = 0,
    BeginMetafile = 1,
    EndMetafile = 2,
    BeginPicture = 3,
    BeginPictureBody = 4,
    EndPicture = 5,
    BeginSegment = 6,
    EndSegment = 7,
    BeginFigure = 8,
    EndFigure = 9,
    BeginProtection = 13,
    EndProtection = 14,
    BeginCompoundLine = 15,
    EndCompoundLine = 16,
    BeginCompoundTextPath = 17,
    EndCompoundTextPath = 18,
    BeginTileArray = 19,
    EndTileArray = 20,
    BeginAppStruct = 21,
    BeginAppStructBody = 22,
    EndAppStruct = 23,
    MetafileVersion = 1,
    MetafileDescription = 2,
    VdcType = 3,
    IntegerPrecision = 4,
    RealPrecision = 5,
    IndexPrecision = 6,
    ColorPrecision = 7,
    ColorIndexPrecision = 8,
    MaximumColorIndex = 9,
    ColorValueExtent = 10,
    MetafileElementList = 11,
    MetafileDefaultsReplacement = 12,
    FontList = 13,
    CharacterSetList = 14,
    CharacterCodingAnnouncer = 15,
    NamePrecision = 16,
    MaximumVdcExtent = 17,
    SegmentPriorityExtent = 18,
    ColorModel = 19,
    ColorCalibration = 20,
    FontProperties = 21,
    GlyphMapping = 22,
    SymbolLibrariList = 23,
    PictureDirectory = 24,
    ScalingMode = 1,
    ColorMode = 2,
    LineWidthMode = 3,
    MarkerSizeMode = 4,
    EdgeWidthMode = 5,
    VdcExtent = 6,
    BackgroundColor = 7,
    DeviceViewport = 8,
    DeviceViewportMode = 9,
    DeviceViewportMapping = 10,
    LineRep = 11,
    MarkerRep = 12,
    TextRep = 13,
    FillRep = 14,
    EdgeRep = 15,
    InteriorStyleMode = 16,
    LineEdgeTypeDef = 17,
    HatchStyleDef = 18,
    PatternDef = 19,
    AppStructDir = 20,
    VdcIntegerPrecision = 1,
    VdcRealPrec = 2,
    AuxiliaryColor = 3,
    Transparency = 4,
    ClipRect = 5,
    ClipIndicator = 6,
    LineClipMode = 7,
    MarkerClipMode = 8,
    EdgeClipMode = 9,
    NewRegion = 10,
    SavePrimContext = 11,
    RestorePrimContext = 12,
    ProtectionIndicator = 17,
    TextPathMode = 18,
    MitreLimit = 19,
    TransparentCellColor = 20,
    Polyline = 1,
    DisjointPolyline = 2,
    Polymarker = 3,
    Text = 4,
    RestrictedText = 5,
    AppendText = 6,
    Polygon = 7,
    PolygonSet = 8,
    CellArray = 9,
    GDP = 10,
    Rectangle = 11,
    Circle = 12,
    CircularArc3Point = 13,
    CircularArc3PointClose = 14,
    CircularArcCenter = 15,
    CircularArcCenterClose = 16,
    Ellipse = 17,
    EllipticalArc = 18,
    EllipticalArcClose = 19,
    CircularArcCenterReversed = 20,
    ConnectingEdge = 21,
    HyperbolicArc = 22,
    ParabolicArc = 23,
    NUBSpline = 24,
    NURBSpline = 25,
    Polybezier = 26,
    Polysymbol = 27,
    BitonalTile = 28,
    Tile = 29,
    LineIndex = 1,
    LineType = 2,
    LineWidth = 3,
    LineColor = 4,
    MarkerIndex = 5,
    MarkerType = 6,
    MarkerSize = 7,
    MarkerColor = 8,
    TextIndex = 9,
    TextFontIndex = 10,
    TextPrecision = 11,
    CharExpansion = 12,
    CharSpacing = 13,
    TextColor = 14,
    CharHeight = 15,
    CharOrientation = 16,
    TextPath = 17,
    TextAlignment = 18,
    CharSetIndex = 19,
    AltCharSetIndex = 20,
    FillIndex = 21,
    InteriorStyle = 22,
    FillColor = 23,
    HatchIndex = 24,
    PatternIndex = 25,
    EdgeIndex = 26,
    EdgeType = 27,
    EdgeColor = 29,
    EdgeVisibility = 30,
    FillRefPt = 31,
    PatternTable = 32,
    PatternSize = 33,
    ColorTable = 34,
    AspectSourceFlags = 35,
    PickId = 36,
    LineCap = 37,
    LineJoin = 38,
    LineTypeContinuation = 39,
    LineTypeInitialOffset = 40,
    TextScoreType = 41,
    RestrictedTextType = 42,
    InterpolatedInterior = 43,
    EdgeCap = 44,
    EdgeJoin = 45,
    EdgeTypeContinuation = 46,
    EdgeTypeInitialOffset = 47,
    SymbolLibraryIndex = 48,
    SymbolColor = 49,
    SymbolSize = 50,
    SymbolOrientation = 51,
};

struct OpCode
{
    int classCode;
    int opCode;
    int paramLength;
};

bool operator==(OpCode lhs, OpCode rhs)
{
    return lhs.classCode == rhs.classCode
        && lhs.opCode == rhs.opCode
        && lhs.paramLength == rhs.paramLength;
}

std::ostream &operator<<(std::ostream &stream, OpCode value)
{
    return stream << '{' << value.classCode << ", " << value.opCode << ", " << value.paramLength << '}';
}

OpCode header(const std::string &str, int offset = 0)
{
    const unsigned char first = static_cast<unsigned char>(str[offset]);
    const unsigned char second = static_cast<unsigned char>(str[offset + 1]);
    return OpCode{
        first >> 4 & 0xF,
        (first & 0xF) << 3 | (second & 0xE0) >> 5,
        second & 0x1F
    };
}

std::string unpack(const std::string &str, int offset)
{
    return str.substr(offset + 1, str[offset]);
}

int i8(const std::string &str, int offset)
{
    return static_cast<int>(str[offset]);
}

int u8(const std::string &str, int offset)
{
    return static_cast<unsigned char>(str[offset]);
}

int i16(const std::string &str, int offset)
{
    // This is x86 endian
    const char bytes[2]{str[offset+1], str[offset]};
    return *reinterpret_cast<const std::int16_t *>(bytes);
}

int i24(const std::string &str, int offset)
{
    const char bytes[4]{str[offset+2], str[offset+1], str[offset], 0};
    return *reinterpret_cast<const std::int32_t *>(bytes);
}

int i32(const std::string &str, int offset)
{
    const char bytes[4]{str[offset+3], str[offset+2], str[offset+1], str[offset]};
    return *reinterpret_cast<const std::int32_t *>(bytes);
}


const int expectedMetafileElementList[] = {
    53,
    Delimiter, BeginMetafile,
    Delimiter, EndMetafile,
    Delimiter, BeginPicture,
    Delimiter, BeginPictureBody,
    Delimiter, EndPicture,
    MetafileDescriptor, MetafileVersion,
    MetafileDescriptor, MetafileDescription,
    MetafileDescriptor, VdcType,
    MetafileDescriptor, IntegerPrecision,
    MetafileDescriptor, RealPrecision,
    MetafileDescriptor, IndexPrecision,
    MetafileDescriptor, ColorPrecision,
    MetafileDescriptor, ColorIndexPrecision,
    MetafileDescriptor, MaximumColorIndex,
    MetafileDescriptor, ColorValueExtent,
    MetafileDescriptor, MetafileElementList,
    MetafileDescriptor, FontList,
    MetafileDescriptor, CharacterCodingAnnouncer,
    PictureDescriptor, ScalingMode,
    PictureDescriptor, ColorMode,
    PictureDescriptor, LineWidthMode,
    PictureDescriptor, MarkerSizeMode,
    PictureDescriptor, VdcExtent,
    PictureDescriptor, BackgroundColor,
    Control, VdcIntegerPrecision,
    Control, Transparency,
    Control, ClipRect,
    Control, ClipIndicator,
    Primitive, Polyline,
    Primitive, Polymarker,
    Primitive, Text,
    Primitive, Polygon,
    Primitive, CellArray,
    Attribute, LineType,
    Attribute, LineWidth,
    Attribute, LineColor,
    Attribute, MarkerType,
    Attribute, MarkerSize,
    Attribute, MarkerColor,
    Attribute, TextFontIndex,
    Attribute, TextPrecision,
    Attribute, CharExpansion,
    Attribute, CharSpacing,
    Attribute, TextColor,
    Attribute, CharHeight,
    Attribute, CharOrientation,
    Attribute, TextPath,
    Attribute, TextAlignment,
    Attribute, InteriorStyle,
    Attribute, FillColor,
    Attribute, HatchIndex,
    Attribute, PatternIndex,
    Attribute, ColorTable
};

}

namespace
{
class AppendOnlyBuffer : public std::streambuf
{
public:
    explicit AppendOnlyBuffer(std::streamsize limit = std::numeric_limits<std::streamsize>::max())
        : m_limit(limit)
    {
    }

    std::string bytes;

private:
    std::streamsize xsputn(const char *data, std::streamsize length) override
    {
        const std::streamsize accepted = std::min(length, m_limit - static_cast<std::streamsize>(bytes.size()));
        bytes.append(data, static_cast<std::size_t>(accepted));
        return accepted;
    }

    std::streamsize m_limit;
};
}

TEST_CASE("CGM writes a complete metafile to a forward-only stream", "[stream]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    AppendOnlyBuffer buffer;
    std::ostream stream(&buffer);
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);

    writer->beginMetafile("m");
    writer->metafileVersion(1);
    writer->metafileElementList({{0, 1}, {0, 2}, {1, 1}, {1, 11}});
    writer->endMetafile();

    const std::string end = encoding == cgm::Encoding::Binary ? std::string("\x00\x40", 2) : "EndMF;\n";
    REQUIRE(buffer.bytes.size() > end.size());
    REQUIRE(buffer.bytes.substr(buffer.bytes.size() - end.size()) == end);
}

TEST_CASE("CGM reports short writes and stops the writer after a partial prefix", "[stream]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool exceptionsEnabled = GENERATE(false, true);
    AppendOnlyBuffer buffer(1);
    std::ostream stream(&buffer);
    if (exceptionsEnabled)
        stream.exceptions(std::ios::badbit | std::ios::failbit);
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);

    CHECK_THROWS_AS(writer->beginMetafile("m"), std::ios_base::failure);
    stream.clear();
    CHECK_THROWS_AS(writer->metafileVersion(1), std::ios_base::failure);

    REQUIRE(buffer.bytes.size() == 1);
}

namespace
{
const std::vector<cgm::ElementId> minimalElements{{0, 1}, {0, 2}, {1, 1}, {1, 11}};
}

TEST_CASE("CGM requires both mandatory metafile descriptors", "[structure]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool missingVersion = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    writer->beginMetafile("m");
    if (missingVersion)
        writer->metafileElementList(minimalElements);
    else
        writer->metafileVersion(1);
    const std::string before = stream.str();

    CHECK_THROWS_AS(writer->endMetafile(), std::logic_error);

    REQUIRE(stream.str() == before);
}

TEST_CASE("CGM rejects duplicate mandatory metafile descriptors", "[structure]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool duplicateVersion = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(1);
    writer->metafileElementList(minimalElements);
    const std::string before = stream.str();

    if (duplicateVersion)
        CHECK_THROWS_AS(writer->metafileVersion(1), std::logic_error);
    else
        CHECK_THROWS_AS(writer->metafileElementList(minimalElements), std::logic_error);

    REQUIRE(stream.str() == before);
}

TEST_CASE("CGM writes the minimum metafile in either descriptor order", "[structure]")
{
    using namespace std::string_literals;
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool listFirst = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    const std::string begin = encoding == cgm::Encoding::Binary ? "\x00\x22\x01m"s : "BegMF \"m\";\n"s;
    const std::string end = encoding == cgm::Encoding::Binary ? "\x00\x40"s : "EndMF;\n"s;
    const std::string version = encoding == cgm::Encoding::Binary ? "\x10\x22\x00\x01"s : "MFVersion 1;\n"s;
    const std::string elements = encoding == cgm::Encoding::Binary
        ? "\x11\x72\x00\x04\x00\x00\x00\x01\x00\x00\x00\x02\x00\x01\x00\x01\x00\x01\x00\x0b"s
        : "MFElemList \"BegMF EndMF MFVersion MFElemList\";\n"s;

    writer->beginMetafile("m");
    if (listFirst)
        writer->metafileElementList(minimalElements);
    writer->metafileVersion(1);
    if (!listFirst)
        writer->metafileElementList(minimalElements);
    writer->endMetafile();

    REQUIRE(stream.str() == begin + (listFirst ? elements + version : version + elements) + end);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary restores precision defaults for the next metafile", "[binary][structure]")
{
    using namespace std::string_literals;
    writer->beginMetafile("m");
    writer->metafileVersion(1);
    writer->intPrecisionBinary(8);
    writer->indexPrecisionBinary(24);
    writer->metafileElementList(minimalElements);
    writer->endMetafile();
    const std::string expected = stream.str() + "\x00\x22\x01m\x10\x22\x00\x01"
        "\x11\x72\x00\x04\x00\x00\x00\x01\x00\x00\x00\x02\x00\x01\x00\x01\x00\x01\x00\x0b\x00\x40"s;

    writer->beginMetafile("m");
    writer->metafileVersion(1);
    writer->metafileElementList(minimalElements);
    writer->endMetafile();

    requireOutput(expected);
}

namespace
{
const std::vector<cgm::ElementId> polylineElements{
    {0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 1}, {1, 11}, {4, 1}
};

void beginPolylineMetafile(cgm::MetafileWriter &writer)
{
    writer.beginMetafile("m");
    writer.metafileVersion(1);
    writer.metafileElementList(polylineElements);
}
}

TEST_CASE("CGM rejects misplaced picture delimiters", "[structure]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const int invalid = GENERATE(0, 1, 2, 3);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    beginPolylineMetafile(*writer);
    if (invalid != 0)
        writer->beginPicture("p");
    const std::string before = stream.str();

    switch (invalid)
    {
    case 0: CHECK_THROWS_AS(writer->beginPictureBody(), std::logic_error); break;
    case 1: CHECK_THROWS_AS(writer->endPicture(), std::logic_error); break;
    case 2: CHECK_THROWS_AS(writer->beginPicture("other"), std::logic_error); break;
    case 3: CHECK_THROWS_AS(writer->endMetafile(), std::logic_error); break;
    }

    REQUIRE(stream.str() == before);
}

TEST_CASE("CGM requires the picture body before a polyline", "[structure]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    beginPolylineMetafile(*writer);
    writer->beginPicture("p");
    const std::string before = stream.str();

    CHECK_THROWS_AS(writer->polyline({{0, 0}, {2, 3}}), std::logic_error);

    REQUIRE(stream.str() == before);
}

TEST_CASE("CGM permits body size mode changes starting in version two", "[structure]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const int version = GENERATE(1, 2);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(version);
    writer->metafileElementList({{0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 1}, {1, 11}, {2, 3}});
    writer->beginPicture("p");
    writer->beginPictureBody();
    const std::string before = stream.str();

    if (version == 1)
        CHECK_THROWS_AS(writer->lineWidthSpecificationMode(cgm::SpecificationMode::Absolute), std::logic_error);
    else
        CHECK_NOTHROW(writer->lineWidthSpecificationMode(cgm::SpecificationMode::Absolute));

    REQUIRE((stream.str() == before) == (version == 1));
}

TEST_CASE("CGM writes a complete integer polyline picture", "[structure]")
{
    using namespace std::string_literals;
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    const std::string expected = encoding == cgm::Encoding::Binary
        ? "\x00\x22\x01m\x10\x22\x00\x01"
          "\x11\x7f\x00\x22\x00\x08\x00\x00\x00\x01\x00\x00\x00\x02\x00\x00\x00\x03"
          "\x00\x00\x00\x04\x00\x00\x00\x05\x00\x01\x00\x01\x00\x01\x00\x0b\x00\x04\x00\x01"
          "\x00\x62\x01p\x00\x80\x40\x28\x00\x00\x00\x00\x00\x02\x00\x03\x00\xa0\x00\x40"s
        : "BegMF \"m\";\nMFVersion 1;\n"
          "MFElemList \"BegMF EndMF BegPic BegPicBody EndPic MFVersion MFElemList Line\";\n"
          "BegPic \"p\";\nBegPicBody;\nLine 0,0 2,3;\nEndPic;\nEndMF;\n"s;

    beginPolylineMetafile(*writer);
    writer->beginPicture("p");
    writer->beginPictureBody();
    writer->polyline({{0, 0}, {2, 3}});
    writer->endPicture();
    writer->endMetafile();

    REQUIRE(stream.str() == expected);
}

TEST_CASE("CGM starts the second picture with its default size modes", "[structure]")
{
    using namespace std::string_literals;
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    writer->beginMetafile("m");
    writer->metafileVersion(1);
    writer->metafileElementList({{0, 1}, {0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 1}, {1, 11}, {2, 3}, {5, 3}});
    writer->beginPicture("p");
    writer->lineWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    writer->beginPictureBody();
    writer->endPicture();
    writer->beginPicture("q");
    writer->beginPictureBody();
    const std::string expected = stream.str() + (encoding == cgm::Encoding::Binary
        ? "\x50\x64\x00\x01\x80\x00\x00\xa0\x00\x40"s : "LineWidth 1.5;\nEndPic;\nEndMF;\n"s);

    writer->lineWidth(1.5f);
    writer->endPicture();
    writer->endMetafile();

    REQUIRE(stream.str() == expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary selects the command form by parameter length", "[binary][framing]")
{
    using namespace std::string_literals;

    struct Case
    {
        int textLength;
        std::string header;
    };

    const Case test = GENERATE(
        Case{0, "\x10\x41"s},
        Case{1, "\x10\x42"s},
        Case{29, "\x10\x5e"s},
        Case{30, "\x10\x5f\x00\x1f"s});
    const std::string text(test.textLength, 'x');
    const std::string length(1, static_cast<char>(test.textLength));
    const std::string padding((1 + test.textLength) % 2, '\0');
    const std::string expected = test.header + length + text + padding + "\x00\x40"s;

    writeDescriptionAndEndMetafile(text);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary continues a command while writing a byte range", "[binary][framing]")
{
    using namespace std::string_literals;

    const bool continued = GENERATE(false, true);
    const std::string firstChunk(10237, 'x');
    const std::string text = continued ? firstChunk + 'y' : firstChunk;
    const std::string command = continued ? "\x10\x5f\xa8\x00\xff\x27\xfe"s
                                          : "\x10\x5f\x28\x00\xff\x27\xfd"s;
    const std::string tail = continued ? "\x00\x01y\x00"s : ""s;
    const std::string expected = command + firstChunk + tail + "\x00\x40"s;

    writeDescriptionAndEndMetafile(text);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary continues a command while writing individual octets", "[binary][framing]")
{
    using namespace std::string_literals;

    const bool continued = GENERATE(false, true);
    const int columns = continued ? 10222 : 10220;
    std::vector<int> cells(columns, 0x31);
    cells[10219] = 0x32;
    if (continued)
    {
        cells[10220] = 0x33;
        cells[10221] = 0x34;
    }
    const std::string command = continued ? "\x41\x3f\xa8\x00"s : "\x41\x3f\x28\x00"s;
    const std::string dimensions = continued ? "\x27\xee\x00\x01"s : "\x27\xec\x00\x01"s;
    const std::string parameters = std::string{"\x00\x00\x00\x00\x00\x02\x00\x02\x00\x02\x00\x00", 12}
        + dimensions + "\x00\x08\x00\x01"s;
    const std::string tail = continued ? "\x00\x02\x33\x34"s : ""s;
    const std::string expected = command + parameters + std::string(10219, '\x31')
        + '\x32' + tail + "\x00\x40"s;

    writer->cellArray({0, 0}, {2, 2}, {2, 0}, 8, columns, 1, cells.data());
    writer->endMetafile();

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes begin metafile", "[binary]")
{
    const char ident[]{"cgm unit test"};

    writer->beginMetafile(ident);

    const std::string str = stream.str();
    const int encodedLength = numOf(ident) - 1;
    REQUIRE(str.size() == std::size_t(3 + encodedLength));
    const char *data = str.data();
    REQUIRE(header(str) == OpCode{Delimiter, BeginMetafile, numOf(ident)});
    REQUIRE(int(data[2]) == encodedLength);
    REQUIRE(unpack(str, 2) == "cgm unit test");
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes end metafile", "[binary]")
{
    writer->endMetafile();

    const std::string str = stream.str();
    REQUIRE(str.size() == 2);
    REQUIRE(header(str) == OpCode{Delimiter, EndMetafile, 0});
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes begin picture", "[binary]")
{
    const char ident[]{"cgm unit test"};

    writer->beginPicture(ident);

    const std::string str = stream.str();
    const int encodedLength = numOf(ident) - 1;
    REQUIRE(str.size() == std::size_t(3 + encodedLength));
    const char *data = str.data();
    REQUIRE(header(str) == OpCode{Delimiter, BeginPicture, numOf(ident)});
    REQUIRE(int(data[2]) == encodedLength);
    REQUIRE(str.substr(3) == "cgm unit test");
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes begin picture body", "[binary]")
{
    writer->beginPictureBody();

    const std::string str = stream.str();
    REQUIRE(str.size() == 2);
    REQUIRE(header(str) == OpCode{Delimiter, BeginPictureBody, 0});
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes end picture", "[binary]")
{
    writer->endPicture();

    const std::string str = stream.str();
    REQUIRE(str.size() == 2);
    REQUIRE(header(str) == OpCode{Delimiter, EndPicture, 0});
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes metafile version", "[binary]")
{
    writer->metafileVersion(2);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, MetafileVersion, 2});
    REQUIRE(i16(str, 2) == 2);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes metafile description", "[binary]")
{
    const char ident[]{"this is a foo widget"};

    writer->metafileDescription(ident);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + arraySize(ident) + pad1);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, MetafileDescription, numOf(ident)});
    REQUIRE(unpack(str, 2) == ident);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary selects the string length form at 255 octets", "[binary][string]")
{
    using namespace std::string_literals;

    struct Case
    {
        int length;
        std::string prefix;
        std::string padding;
    };

    const Case test = GENERATE(
        Case{254, "\x10\x5f\x00\xff\xfe"s, "\x00"s},
        Case{255, "\x10\x5f\x01\x02\xff\x00\xff"s, ""s});
    const std::string description(test.length, 'x');
    const std::string expected = test.prefix + description + test.padding + "\x00\x40"s;

    writeDescriptionAndEndMetafile(description);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary terminates a full final string chunk", "[binary][string]")
{
    using namespace std::string_literals;

    const bool twoChunks = GENERATE(false, true);
    CAPTURE(twoChunks);
    const std::string description(twoChunks ? 20480 : 10240, 'x');
    const std::string firstHeader = twoChunks ? "\x10\x5f\xa8\x00\xff\xa8\x00"s
                                              : "\x10\x5f\xa8\x00\xff\x28\x00"s;
    const std::string middlePartition = twoChunks
        ? "\xa8\x00"s + std::string(3, 'x') + "\x28\x00"s + std::string(10235, 'x')
        : ""s;
    const std::string finalPartition = twoChunks ? "\x00\x05xxxxx"s : "\x00\x03xxx"s;
    const std::string expected = firstHeader + std::string(10237, 'x')
        + middlePartition + finalPartition + "\x00\x00\x40"s;

    writeDescriptionAndEndMetafile(description);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary writes consecutive string chunks from their own data", "[binary][string]")
{
    using namespace std::string_literals;

    const std::string description = std::string(10240, 'a') + std::string(10240, 'b') + 'c';
    const std::string firstPartition = "\x10\x5f\xa8\x00\xff\xa8\x00"s + std::string(10237, 'a');
    const std::string middlePartition = "\xa8\x00"s + "aaa\xa8\x00"s + std::string(10235, 'b');
    const std::string finalPartition = "\x00\x08"s + "bbbbb\x00\x01"s + 'c';
    const std::string expected = firstPartition + middlePartition + finalPartition + "\x00\x40"s;

    writeDescriptionAndEndMetafile(description);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes the VDC type", "[binary]")
{
    struct Case
    {
        cgm::VdcType value;
        int expected;
    };

    const Case test = GENERATE(Case{cgm::VdcType::Integer, 0}, Case{cgm::VdcType::Real, 1});
    CAPTURE(test.expected);

    writer->vdcType(test.value);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, VdcType, 2});
    REQUIRE(i16(str, 2) == test.expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes integer precision", "[binary]")
{
    writer->intPrecisionBinary(32);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, IntegerPrecision, 2});
    REQUIRE(i16(str, 2) == 32);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary integer precision changes size of subsequent encoded integers", "[binary]")
{
    writer->intPrecisionBinary(32);
    writer->intPrecisionBinary(8);
    writer->intPrecisionBinary(16);
    writer->intPrecisionBinary(24);
    writer->intPrecisionBinary(32);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen*5 + 2 + 4 + 2 + 2 + 4);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, IntegerPrecision, 2});
    REQUIRE(i16(str, 2) == 32);
    REQUIRE(header(str, 4) == OpCode{MetafileDescriptor, IntegerPrecision, 4});
    REQUIRE(i32(str, 6) == 8);
    REQUIRE(header(str, 10) == OpCode{MetafileDescriptor, IntegerPrecision, 1});
    REQUIRE(i8(str, 12) == 16);
    REQUIRE(header(str, 14) == OpCode{MetafileDescriptor, IntegerPrecision, 2});
    REQUIRE(i16(str, 16) == 24);
    REQUIRE(header(str, 18) == OpCode{MetafileDescriptor, IntegerPrecision, 3});
    REQUIRE(i24(str, 20) == 32);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes signed integer precision boundaries", "[binary][integer]")
{
    using namespace std::string_literals;
    struct Case
    {
        int width;
        int minimum;
        int maximum;
        std::string expected;
    };

    const Case test = GENERATE(
        Case{8, -128, 127, "\x10\x82\x00\x08\x10\x21\x80\x00\x10\x21\x7f\x00"s},
        Case{16, -32768, 32767, "\x10\x82\x00\x10\x10\x22\x80\x00\x10\x22\x7f\xff"s},
        Case{24, -8388608, 8388607, "\x10\x82\x00\x18\x10\x23\x80\x00\x00\x00\x10\x23\x7f\xff\xff\x00"s},
        Case{32, std::numeric_limits<int>::min(), std::numeric_limits<int>::max(),
             "\x10\x82\x00\x20\x10\x24\x80\x00\x00\x00\x10\x24\x7f\xff\xff\xff"s});
    CAPTURE(test.width);

    // Use a single-integer element to exercise the operand codec in isolation.
    writer->intPrecisionBinary(test.width);
    writer->metafileVersion(test.minimum);
    writer->metafileVersion(test.maximum);

    requireOutput(test.expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary rejects integers outside the active signed range", "[binary][integer]")
{
    const int width = GENERATE(8, 16, 24);
    const bool belowMinimum = GENERATE(false, true);
    const int limit = 1 << (width - 1);
    const int invalid = belowMinimum ? -limit - 1 : limit;
    CAPTURE(width, invalid);
    writer->intPrecisionBinary(width);
    const std::string before = stream.str();

    REQUIRE_THROWS_AS(writer->metafileVersion(invalid), std::out_of_range);

    REQUIRE(stream.str() == before);
    writer->metafileVersion(1);
    REQUIRE(stream.str() == before + std::string("\x10", 1)
        + static_cast<char>(0x20 | (width / 8))
        + std::string(width / 8 - 1, '\0') + '\x01'
        + std::string((width / 8) % 2, '\0'));
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes real precision", "[binary]")
{
    writer->realPrecisionBinary(cgm::RealPrecision::Floating, 9, 23);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 6);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, RealPrecision, 6});
    REQUIRE(i16(str, 2) == 0);
    REQUIRE(i16(str, 4) == 9);
    REQUIRE(i16(str, 6) == 23);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary keeps the real representation enumeration at 16 bits", "[binary][enumeration]")
{
    using namespace std::string_literals;
    struct Case
    {
        int integerWidth;
        cgm::RealPrecision representation;
        int firstWidth;
        int secondWidth;
        std::string expected;
    };

    const Case test = GENERATE(
        Case{8, cgm::RealPrecision::Fixed, 16, 16, "\x10\x82\x00\x08\x10\xa4\x00\x01\x10\x10"s},
        Case{24, cgm::RealPrecision::Floating, 9, 23,
             "\x10\x82\x00\x18\x10\xa8\x00\x00\x00\x00\x09\x00\x00\x17"s},
        Case{32, cgm::RealPrecision::Floating, 12, 52,
             "\x10\x82\x00\x20\x10\xaa\x00\x00\x00\x00\x00\x0c\x00\x00\x00\x34"s});
    CAPTURE(test.integerWidth);

    writer->intPrecisionBinary(test.integerWidth);
    writer->realPrecisionBinary(test.representation, test.firstWidth, test.secondWidth);

    requireOutput(test.expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary keeps the text flag at 16 bits with mixed operands", "[binary][enumeration]")
{
    using namespace std::string_literals;

    writer->intPrecisionBinary(8);
    writer->indexPrecisionBinary(24);
    const std::string expected = stream.str() + "\x40\x88\x12\x34\xff\xfe\x00\x01\x01x"s;

    writer->text({0x1234, -2}, cgm::TextFlag::Final, "x");

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes real operands at the declared fixed-point precision", "[binary][fixed-real]")
{
    using namespace std::string_literals;
    struct Case
    {
        int width;
        float value;
        std::string expected;
    };

    const Case test = GENERATE(
        Case{16, -1.25f, "\x10\xa6\x00\x01\x00\x10\x00\x10\x51\xa4\xff\xfe\xc0\x00"s},
        Case{32, -1.25f, "\x10\xa6\x00\x01\x00\x20\x00\x20\x51\xa8\xff\xff\xff\xfe\xc0\x00\x00\x00"s},
        Case{16, -32768.0f, "\x10\xa6\x00\x01\x00\x10\x00\x10\x51\xa4\x80\x00\x00\x00"s},
        Case{16, 32767.5f, "\x10\xa6\x00\x01\x00\x10\x00\x10\x51\xa4\x7f\xff\x80\x00"s},
        Case{32, -2147483648.0f, "\x10\xa6\x00\x01\x00\x20\x00\x20\x51\xa8\x80\x00\x00\x00\x00\x00\x00\x00"s},
        Case{32, 2147483520.0f, "\x10\xa6\x00\x01\x00\x20\x00\x20\x51\xa8\x7f\xff\xff\x80\x00\x00\x00\x00"s});
    CAPTURE(test.width, test.value);

    setFixedPrecision(test.width);
    writer->charSpacing(test.value);

    requireOutput(test.expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary rejects operands outside the active fixed-point range", "[binary][fixed-real]")
{
    using namespace std::string_literals;
    struct Case
    {
        int width;
        float value;
    };

    const Case test = GENERATE(
        Case{16, 32768.0f},
        Case{16, -32769.0f},
        Case{32, 2147483648.0f},
        Case{32, -2147483904.0f},
        Case{16, std::numeric_limits<float>::infinity()});
    CAPTURE(test.width, test.value);
    setFixedPrecision(test.width);
    const std::string expected = stream.str() + "\x00\x40"s;

    REQUIRE_THROWS_AS(writer->charSpacing(test.value), std::out_of_range);
    writer->endMetafile();

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary rejects invalid fixed-point precision declarations", "[binary][fixed-real]")
{
    const int fractionalWidth = GENERATE(0, 24, 32);

    REQUIRE_THROWS_AS(
        writer->realPrecisionBinary(cgm::RealPrecision::Fixed, 16, fractionalWidth),
        std::invalid_argument);

    REQUIRE(stream.str().empty());
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary preserves exact fixed-point operands in real attributes", "[binary][fixed-real]")
{
    using namespace std::string_literals;
    using WriteExactReal = void (cgm::MetafileWriter::*)(cgm::FixedPointReal);
    struct Case
    {
        WriteExactReal write;
        std::string header;
    };

    const Case test = GENERATE(
        Case{static_cast<WriteExactReal>(&cgm::MetafileWriter::lineWidth), "\x50\x68"s},
        Case{static_cast<WriteExactReal>(&cgm::MetafileWriter::markerSize), "\x50\xe8"s},
        Case{static_cast<WriteExactReal>(&cgm::MetafileWriter::charExpansion), "\x51\x88"s},
        Case{static_cast<WriteExactReal>(&cgm::MetafileWriter::charSpacing), "\x51\xa8"s});
    const cgm::FixedPointReal value{0x12345678, 1};
    setFixedPrecision(32);
    const std::string expected = stream.str() + test.header + "\x12\x34\x56\x78\x00\x00\x00\x01"s;

    ((*writer).*test.write)(value);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary preserves both exact text alignment offsets", "[binary][fixed-real]")
{
    using namespace std::string_literals;
    setFixedPrecision(32);
    const std::string expected = stream.str() + "\x52\x54\x00\x04\x00\x06"s
        + "\x12\x34\x56\x78\x00\x00\x00\x01\xff\xff\xff\xfe\xc0\x00\x00\x00"s;

    writer->textAlignment(cgm::HorizAlign::Continuous, cgm::VertAlign::Continuous,
        cgm::FixedPointReal{0x12345678, 1}, cgm::FixedPointReal{-2, 0xc0000000});

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary writes the exact 16.16 upper boundary by default", "[binary][fixed-real]")
{
    const cgm::FixedPointReal value{32767, 0xffff0000};

    writer->charSpacing(value);

    requireOutput(std::string("\x51\xa4\x7f\xff\xff\xff", 6));
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary rejects exact operands that cannot fit 16.16", "[binary][fixed-real]")
{
    const cgm::FixedPointReal value = GENERATE(
        cgm::FixedPointReal{0, 1}, cgm::FixedPointReal{32768, 0});

    REQUIRE_THROWS_AS(writer->charSpacing(value), std::out_of_range);

    REQUIRE(stream.str().empty());
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes general real operands as IEEE floating point", "[binary][float-real]")
{
    using namespace std::string_literals;
    struct Case
    {
        int exponentWidth;
        int fractionWidth;
        double value;
        std::string encoded;
    };
    const Case test = GENERATE(
        Case{9, 23, 1.25, "\x51\xa4\x3f\xa0\x00\x00"s},
        Case{9, 23, -0.0, "\x51\xa4\x80\x00\x00\x00"s},
        Case{9, 23, std::numeric_limits<float>::denorm_min(), "\x51\xa4\x00\x00\x00\x01"s},
        Case{12, 52, 1.0000000000000002, "\x51\xa8\x3f\xf0\x00\x00\x00\x00\x00\x01"s},
        Case{12, 52, -0.0, "\x51\xa8\x80\x00\x00\x00\x00\x00\x00\x00"s},
        Case{12, 52, std::numeric_limits<double>::denorm_min(), "\x51\xa8\x00\x00\x00\x00\x00\x00\x00\x01"s});
    writer->realPrecisionBinary(cgm::RealPrecision::Floating, test.exponentWidth, test.fractionWidth);
    const std::string expected = stream.str() + test.encoded;

    writer->charSpacing(cgm::FloatingPointReal{test.value});

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary rejects non-finite and overflowing floating operands", "[binary][float-real]")
{
    using namespace std::string_literals;
    const double value = GENERATE(
        std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::max());
    writer->realPrecisionBinary(cgm::RealPrecision::Floating, 9, 23);
    const std::string expected = stream.str() + "\x00\x40"s;

    REQUIRE_THROWS_AS(writer->charSpacing(cgm::FloatingPointReal{value}), std::out_of_range);
    writer->endMetafile();

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes index precision", "[binary]")
{
    writer->indexPrecisionBinary(16);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, IndexPrecision, 2});
    REQUIRE(i16(str, 2) == 16);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary changes index width independently of integer width", "[binary][index]")
{
    using namespace std::string_literals;
    struct Case
    {
        int width;
        std::string descriptorAndIndex;
    };

    const Case test = GENERATE(
        Case{8, "\x10\xc1\x08\x00\x50\x41\xfe\x00"s},
        Case{16, "\x10\xc1\x10\x00\x50\x42\xff\xfe"s},
        Case{24, "\x10\xc1\x18\x00\x50\x43\xff\xff\xfe\x00"s},
        Case{32, "\x10\xc1\x20\x00\x50\x44\xff\xff\xff\xfe"s});
    const std::string expected = "\x10\x82\x00\x08"s + test.descriptorAndIndex + "\x10\x21\x01\x00"s;
    CAPTURE(test.width);

    writer->intPrecisionBinary(8);
    writer->indexPrecisionBinary(test.width);
    writer->lineType(-2);
    writer->metafileVersion(1);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary retains the default index width after an integer precision change", "[binary][index]")
{
    writer->intPrecisionBinary(8);

    writer->lineType(-2);

    requireOutput(std::string("\x10\x82\x00\x08\x50\x42\xff\xfe", 8));
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary rejects unsupported index precision declarations", "[binary][index]")
{
    const int width = GENERATE(0, 12, 40);

    REQUIRE_THROWS_AS(writer->indexPrecisionBinary(width), std::invalid_argument);

    REQUIRE(stream.str().empty());
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes color precision", "[binary]")
{
    writer->colorPrecisionBinary(16);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, ColorPrecision, 2});
    REQUIRE(i16(str, 2) == 16);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary color precision changes size of subsequent encoded colors", "[binary]")
{
    writer->colorPrecisionBinary(16);

    writer->backgroundColor(10, 20, 30);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen*2 + 2 + 3*2);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, ColorPrecision, 2});
    REQUIRE(i16(str, 2) == 16);
    REQUIRE(header(str, 4) == OpCode{PictureDescriptor, BackgroundColor, 6});
    REQUIRE(i16(str, 6) == 10);
    REQUIRE(i16(str, 8) == 20);
    REQUIRE(i16(str, 10) == 30);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes color index precision", "[binary]")
{
    writer->colorIndexPrecisionBinary(8);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, ColorIndexPrecision, 2});
    REQUIRE(i16(str, 2) == 8);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary color index precision changes size of subsequent encoded indices", "[binary]")
{
    writer->colorIndexPrecisionBinary(32);

    writer->lineColor(655360);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen*2 + 2 + 4);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, ColorIndexPrecision, 2});
    REQUIRE(i16(str, 2) == 32);
    REQUIRE(header(str, 4) == OpCode{Attribute, LineColor, 4});
    REQUIRE(i32(str, 6) == 655360);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes maximum color index", "[binary]")
{
    writer->maximumColorIndex(63);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, MaximumColorIndex, 1});
    REQUIRE(i8(str, 2) == 63);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes color value extent", "[binary]")
{
    writer->colorValueExtent(0, 63, 2, 31, 4, 15);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 6);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, ColorValueExtent, 6});
    REQUIRE(i8(str, 2) == 0);
    REQUIRE(i8(str, 3) == 2);
    REQUIRE(i8(str, 4) == 4);
    REQUIRE(i8(str, 5) == 63);
    REQUIRE(i8(str, 6) == 31);
    REQUIRE(i8(str, 7) == 15);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes metafile element list", "[binary]")
{
    writer->metafileElementList();

    const std::string str = stream.str();
    // 31 bytes?  Seems wrong....
    const int paramLength = 31;
    REQUIRE(str.size() == headerLen + 2 + i16(str, 2));
    REQUIRE(header(str) == OpCode{MetafileDescriptor, MetafileElementList, paramLength});
    int offset = 4;
    for (int value : expectedMetafileElementList)
    {
        REQUIRE(i16(str, offset) == value);
        offset += 2;
    }
}

// TODO: implement this?
//SECTION("metafile defaults replacement")
//{
//    writer->metafileDefaultsReplacement();

//    REQUIRE(stream.str() == "BegMFDefaults;\n"
//        "EndMFDefaults;\n");
//}
TEST_CASE_METHOD(BinaryWriterFixture, "Binary writes explicit element IDs at index precision", "[binary]")
{
    using namespace std::string_literals;
    writer->intPrecisionBinary(8);
    writer->indexPrecisionBinary(24);
    const std::string expected = stream.str() + "\x11\x6d\x02\x00\x00\x00\x00\x00\x01\x00\x00\x04\x00\x00\x01\x00"s;

    writer->metafileElementList({{0, 1}, {4, 1}});

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes font list", "[binary]")
{
    std::vector<std::string> fonts{"Hershey Simplex", "Hershey Roman"};

    writer->fontList(fonts);

    const std::string str = stream.str();
    const int paramLength = static_cast<int>(fonts.size()) +
        std::accumulate(fonts.begin(), fonts.end(), 0, [](int sum, const std::string &str) { return sum + static_cast<int>(str.size()); });
    REQUIRE(str.size() == headerLen + paramLength);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, FontList, paramLength});
    REQUIRE(unpack(str, 2) == "Hershey Simplex");
    REQUIRE(unpack(str, 2 + 1 + fonts[0].size()) == "Hershey Roman");
}

// character set list
TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes character coding announcer", "[binary]")
{
    writer->characterCodingAnnouncer(cgm::CharCodeAnnouncer::Basic8Bit);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{MetafileDescriptor, CharacterCodingAnnouncer, 2});
    REQUIRE(i16(str, 2) == static_cast<int>(cgm::CharCodeAnnouncer::Basic8Bit));
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes scaling mode", "[binary]")
{
    const cgm::ScalingMode value = GENERATE(
        cgm::ScalingMode::Abstract,
        cgm::ScalingMode::Metric);
    CAPTURE(static_cast<int>(value));

    writer->scalingMode(value, 1.0f);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 6);
    REQUIRE(header(str) == OpCode{PictureDescriptor, ScalingMode, 6});
    REQUIRE(i16(str, 2) == static_cast<int>(value));
    // TODO: verify the scale factor encoded as 16.16 fixed-point.
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary writes the scaling factor at the last floating precision", "[binary][scaling]")
{
    using namespace std::string_literals;
    const cgm::ScalingMode mode = GENERATE(cgm::ScalingMode::Abstract, cgm::ScalingMode::Metric);
    const int floatingWidth = GENERATE(0, 32, 64);
    if (floatingWidth != 0)
    {
        const int exponent = floatingWidth == 32 ? 9 : 12;
        writer->realPrecisionBinary(cgm::RealPrecision::Floating, exponent, floatingWidth - exponent);
    }
    setFixedPrecision(32);
    const std::string factor = floatingWidth == 64
        ? "\x3f\xf4\x00\x00\x00\x00\x00\x00"s : "\x3f\xa0\x00\x00"s;
    const std::string expected = stream.str() + '\x20' + (floatingWidth == 64 ? '\x2a' : '\x26')
        + '\0' + static_cast<char>(mode) + factor;

    writer->scalingMode(mode, 1.25f);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes color selection mode", "[binary]")
{
    const cgm::ColorMode value = GENERATE(
        cgm::ColorMode::Indexed,
        cgm::ColorMode::Direct);
    CAPTURE(static_cast<int>(value));

    writer->colorSelectionMode(value);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{PictureDescriptor, ColorMode, 2});
    REQUIRE(i16(str, 2) == static_cast<int>(value));
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes line width specification mode", "[binary]")
{
    const cgm::SpecificationMode value = GENERATE(
        cgm::SpecificationMode::Absolute,
        cgm::SpecificationMode::Scaled);
    CAPTURE(static_cast<int>(value));

    writer->lineWidthSpecificationMode(value);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{PictureDescriptor, LineWidthMode, 2});
    REQUIRE(i16(str, 2) == static_cast<int>(value));
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes marker size specification mode", "[binary]")
{
    const cgm::SpecificationMode value = GENERATE(
        cgm::SpecificationMode::Absolute,
        cgm::SpecificationMode::Scaled);
    CAPTURE(static_cast<int>(value));

    writer->markerSizeSpecificationMode(value);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{PictureDescriptor, MarkerSizeMode, 2});
    REQUIRE(i16(str, 2) == static_cast<int>(value));
}

// edge width specification mode
TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes vdc extent", "[binary]")
{
    writer->vdcExtent(32, 64, 640, 480);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 4*2);
    REQUIRE(header(str) == OpCode{PictureDescriptor, VdcExtent, 4*2});
    REQUIRE(i16(str, 2) == 32);
    REQUIRE(i16(str, 4) == 64);
    REQUIRE(i16(str, 6) == 640);
    REQUIRE(i16(str, 8) == 480);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes background color", "[binary]")
{
    writer->backgroundColor(128, 64, 32);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 3 + pad1);
    REQUIRE(header(str) == OpCode{PictureDescriptor, BackgroundColor, 3});
    REQUIRE(u8(str, 2) == 128);
    REQUIRE(u8(str, 3) == 64);
    REQUIRE(u8(str, 4) == 32);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes vdc integer precision", "[binary]")
{
    writer->vdcIntegerPrecisionBinary(16);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Control, VdcIntegerPrecision, 2});
    REQUIRE(i16(str, 2) == 16);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary rejects 8-bit VDC integer precision without writing", "[binary][vdc]")
{
    const std::string before = stream.str();

    CHECK_THROWS_AS(writer->vdcIntegerPrecisionBinary(8), std::invalid_argument);

    requireOutput(before);
}

// vdc real precision
// auxiliary color
// transparency
TEST_CASE_METHOD(BinaryWriterFixture, "Binary VDC precision applies independently to later coordinates", "[binary][vdc]")
{
    using namespace std::string_literals;
    writer->intPrecisionBinary(8);
    writer->indexPrecisionBinary(24);
    writer->vdcIntegerPrecisionBinary(32);
    const std::string expected = stream.str()
        + "\x51\xe4\x00\x01\x00\x00\x50\x43\xff\xff\xfe\x00\x10\x21\x01\x00"s;

    writer->charHeight(65536);
    writer->lineType(-2);
    writer->metafileVersion(1);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary VDC precision resets for a new picture", "[binary][vdc]")
{
    using namespace std::string_literals;
    writer->beginPicture("first");
    writer->vdcIntegerPrecisionBinary(24);
    writer->endPicture();
    writer->beginPicture("second");
    const std::string expected = stream.str() + "\x51\xe2\x01\x00"s;

    writer->charHeight(256);

    requireOutput(expected);
}


TEST_CASE("Writers preserve the direction of real VDC rectangle corners", "[vdc]")
{
    using namespace std::string_literals;
    const bool binary = GENERATE(false, true);
    const bool extent = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->vdcType(cgm::VdcType::Real);
    const std::string prefix = stream.str();

    if (extent)
        writer->vdcExtentReal({0.875, 0.75}, {0.25, 0.125});
    else
        writer->clipRectangleReal({0.875, 0.75}, {0.25, 0.125});

    const std::string expected = binary
        ? (extent ? "\x20\xd0"s : "\x30\xb0"s) + "\0\0\xe0\0\0\0\xc0\0\0\0\x40\0\0\0\x20\0"s
        : (extent ? "VDCExt "s : "ClipRect "s) + "0.875,0.75 0.25,0.125;\n";
    CHECK(stream.str() == prefix + expected);
}

TEST_CASE("Writers reject rectangle coordinate types that conflict with VDC TYPE", "[vdc]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool extent = GENERATE(false, true);
    const bool real = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    writer->vdcType(real ? cgm::VdcType::Real : cgm::VdcType::Integer);
    const std::string before = stream.str();

    if (extent && real)
        CHECK_THROWS_AS(writer->vdcExtent(0, 0, 1, 1), std::logic_error);
    else if (extent)
        CHECK_THROWS_AS(writer->vdcExtentReal({0.0, 0.0}, {1.0, 1.0}), std::logic_error);
    else if (real)
        CHECK_THROWS_AS(writer->clipRectangle(0, 0, 1, 1), std::logic_error);
    else
        CHECK_THROWS_AS(writer->clipRectangleReal({0.0, 0.0}, {1.0, 1.0}), std::logic_error);

    CHECK(stream.str() == before);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes clip rectangle", "[binary]")
{
    writer->clipRectangle(10, 20, 32, 64);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 4*2);
    REQUIRE(header(str) == OpCode{Control, ClipRect, 4*2});
    REQUIRE(i16(str, 2) == 10);
    REQUIRE(i16(str, 4) == 20);
    REQUIRE(i16(str, 6) == 32);
    REQUIRE(i16(str, 8) == 64);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes clip indicator", "[binary]")
{
    writer->clipIndicator(true);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Control, ClipIndicator, 2});
    REQUIRE(i16(str, 2) == 1);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes polyline", "[binary]")
{
    const std::vector<cgm::Point<int>> points{{11, 12}, {21, 22}};

    writer->polyline(points);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 4*2);
    REQUIRE(header(str) == OpCode{Primitive, Polyline, 4*2});
    REQUIRE(i16(str, 2) == 11);
    REQUIRE(i16(str, 4) == 12);
    REQUIRE(i16(str, 6) == 21);
    REQUIRE(i16(str, 8) == 22);
}

namespace
{

using namespace std::string_literals;

const std::vector<cgm::RealVdcPoint> fractionalPolyline{{1.5, -2.25}, {-0.5, 0.25}};
const std::string fixed16PolylineBytes =
    "\x40\x30\x00\x01\x80\x00\xff\xfd\xc0\x00\xff\xff\x80\x00\x00\x00\x40\x00"s;

}


TEST_CASE("Writers preserve standard element set entries and explicit IDs", "[elements]")
{
    using namespace std::string_literals;
    const bool binary = GENERATE(false, true);
    const auto fixture = GENERATE(table<cgm::MetafileElementSet, int, int, std::string>({
        {cgm::MetafileElementSet::Drawing, 1, 0, "DRAWINGSET"},
        {cgm::MetafileElementSet::DrawingPlusControl, 1, 1, "DRAWINGPLUS"},
        {cgm::MetafileElementSet::Version2, 2, 2, "VERSION2"},
        {cgm::MetafileElementSet::ExtendedPrimitives, 2, 3, "EXTDPRIM"},
        {cgm::MetafileElementSet::Version2Gksm, 2, 4, "VERSION2GKSM"},
        {cgm::MetafileElementSet::Version3, 3, 5, "VERSION3"},
        {cgm::MetafileElementSet::Version4, 4, 6, "VERSION4"}
    }));
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->metafileVersion(std::get<1>(fixture));
    const std::string prefix = stream.str();

    writer->metafileElementListEntries({std::get<0>(fixture), cgm::ElementId{4, 1}});

    const std::string expected = binary
        ? "\x11\x6a\x00\x02\xff\xff\x00"s + static_cast<char>(std::get<2>(fixture)) + "\x00\x04\x00\x01"s
        : "MFElemList \"" + std::get<3>(fixture) + " Line\";\n";
    CHECK(stream.str() == prefix + expected);
}

TEST_CASE("Writers reject elements from a later metafile version in either declaration order", "[elements]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool listFirst = GENERATE(false, true);
    const bool explicitId = GENERATE(false, true);
    const cgm::MetafileElementEntry entry = explicitId
        ? cgm::MetafileElementEntry{cgm::ElementId{0, 21}}
        : cgm::MetafileElementEntry{cgm::MetafileElementSet::Version4};
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    writer->beginMetafile("m");
    if (listFirst)
        writer->metafileElementListEntries({entry});
    else
        writer->metafileVersion(3);
    const std::string before = stream.str();

    if (listFirst)
        CHECK_THROWS_AS(writer->metafileVersion(3), std::invalid_argument);
    else
        CHECK_THROWS_AS(writer->metafileElementListEntries({entry}), std::invalid_argument);

    CHECK(stream.str() == before);
}

TEST_CASE("Writers check explicit entry IDs against their encoding", "[elements]")
{
    const bool binary = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer =
        cgm::create(stream, binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText);
    writer->metafileVersion(4);
    const std::string before = stream.str();

    CHECK_THROWS_AS(writer->metafileElementList({{0, 10}}), std::invalid_argument);
    if (!binary)
        CHECK_THROWS_AS(writer->metafileElementList({{0, 0}}), std::invalid_argument);

    CHECK(stream.str() == before);
}

TEST_CASE("Clear-text element lists resolve version four and segment names", "[elements]")
{
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, cgm::Encoding::ClearText);
    writer->metafileVersion(4);
    const std::string prefix = stream.str();

    writer->metafileElementList({{0, 21}, {1, 24}, {2, 20}, {8, 7}, {9, 1}});

    CHECK(stream.str() == prefix + "MFElemList \"BegAPS PicDir APSDir SegPickPri APSAttr\";\n");
}

TEST_CASE("Binary element list counts are limited by the active integer width", "[elements]")
{
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, cgm::Encoding::Binary);
    writer->intPrecisionBinary(8);
    const std::vector<cgm::MetafileElementEntry> entries(128, cgm::MetafileElementSet::Drawing);
    const std::string before = stream.str();

    CHECK_THROWS_AS(writer->metafileElementListEntries(entries), std::out_of_range);

    CHECK(stream.str() == before);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary VDC real precision uses enumeration and integer widths", "[binary][vdc]")
{
    using namespace std::string_literals;
    writer->intPrecisionBinary(24);
    const std::string expected = stream.str() + "\x30\x48\x00\x00\x00\x00\x0c\x00\x00\x34"s;

    writer->vdcRealPrecisionBinary(cgm::RealPrecision::Floating, 12, 52);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary polylines use VDC real precision independently", "[binary][vdc]")
{
    using namespace std::string_literals;
    const auto fixture = GENERATE(table<cgm::RealPrecision, int, int, std::string>({
        {cgm::RealPrecision::Fixed, 16, 16,
            fixed16PolylineBytes},
        {cgm::RealPrecision::Floating, 9, 23,
            "\x40\x30\x3f\xc0\x00\x00\xc0\x10\x00\x00\xbf\x00\x00\x00\x3e\x80\x00\x00"s},
        {cgm::RealPrecision::Floating, 12, 52,
            "\x40\x3f\x00\x20\x3f\xf8\x00\x00\x00\x00\x00\x00\xc0\x02\x00\x00\x00\x00\x00\x00"
            "\xbf\xe0\x00\x00\x00\x00\x00\x00\x3f\xd0\x00\x00\x00\x00\x00\x00"s}
    }));
    writer->vdcType(cgm::VdcType::Real);
    writer->vdcRealPrecisionBinary(std::get<0>(fixture), std::get<1>(fixture), std::get<2>(fixture));
    writer->realPrecisionBinary(cgm::RealPrecision::Fixed, 32, 32);
    const std::string expected = stream.str() + std::get<3>(fixture);

    writer->polylineReal(fractionalPolyline);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary preserves exact fixed-point polyline coordinates", "[binary][vdc]")
{
    using namespace std::string_literals;
    writer->vdcType(cgm::VdcType::Real);
    writer->vdcRealPrecisionBinary(cgm::RealPrecision::Fixed, 32, 32);
    const std::string expected = stream.str()
        + "\x40\x3f\x00\x20\x7f\xff\xff\xff\x00\x00\x00\x01\xff\xff\xff\xfe\xbf\xff\xff\xff"
          "\x00\x00\x00\x00\x80\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"s;

    writer->polylineReal({{cgm::FixedPointReal{2147483647, 1}, cgm::FixedPointReal{-2, 0xbfffffff}},
        {0.5, 0.0}});

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary rejects polyline coordinates that conflict with VDC TYPE",
    "[binary][vdc]")
{
    const bool realVdc = GENERATE(false, true);
    writer->vdcType(realVdc ? cgm::VdcType::Real : cgm::VdcType::Integer);
    const std::string before = stream.str();

    if (realVdc)
        CHECK_THROWS_AS(writer->polyline({{0, 0}, {1, 1}}), std::logic_error);
    else
        CHECK_THROWS_AS(writer->polylineReal({{0.0, 0.0}, {1.0, 1.0}}), std::logic_error);

    requireOutput(before);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary real VDC precision resets for the next picture", "[binary][vdc]")
{
    using namespace std::string_literals;
    writer->vdcType(cgm::VdcType::Real);
    writer->beginPicture("first");
    writer->vdcRealPrecisionBinary(cgm::RealPrecision::Floating, 12, 52);
    writer->endPicture();
    writer->beginPicture("second");
    const std::string expected = stream.str() + fixed16PolylineBytes;

    writer->polylineReal(fractionalPolyline);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary rejects invalid real VDC precision before writing", "[binary][vdc]")
{
    const std::string before = stream.str();

    CHECK_THROWS_AS(writer->vdcRealPrecisionBinary(cgm::RealPrecision::Fixed, 16, 32), std::invalid_argument);

    requireOutput(before);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary validates all real polyline coordinates before writing", "[binary][vdc]")
{
    writer->vdcType(cgm::VdcType::Real);
    const std::string before = stream.str();

    CHECK_THROWS_AS(writer->polylineReal({{1.5, 0.0}, {3.0, 32768.0}}), std::out_of_range);

    requireOutput(before);
}


TEST_CASE("Writers emit real VDC markers and polygons", "[vdc]")
{
    using namespace std::string_literals;
    const bool binary = GENERATE(false, true);
    const bool polygon = GENERATE(false, true);
    const cgm::Encoding encoding = binary ? cgm::Encoding::Binary : cgm::Encoding::ClearText;
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    writer->vdcType(cgm::VdcType::Real);
    std::vector<cgm::RealVdcPoint> points{{0.25, 0.5}};
    if (polygon)
    {
        points.push_back({0.75, 0.125});
        points.push_back({0.0, 1.0});
    }
    const std::string prefix = stream.str();

    if (polygon)
        writer->polygonReal(points);
    else
        writer->polymarkerReal(points);

    const std::string expected = polygon
        ? (binary ? "\x40\xf8\x00\x00\x40\x00\x00\x00\x80\x00\x00\x00\xc0\x00"
                    "\x00\x00\x20\x00\x00\x00\x00\x00\x00\x01\x00\x00"s
                  : "Polygon 0.25,0.5 0.75,0.125 0,1;\n"s)
        : (binary ? "\x40\x68\x00\x00\x40\x00\x00\x00\x80\x00"s : "Marker 0.25,0.5;\n"s);
    CHECK(stream.str() == prefix + expected);
}

TEST_CASE("Writers reject short marker and polygon lists", "[vdc]")
{
    const cgm::Encoding encoding = GENERATE(cgm::Encoding::Binary, cgm::Encoding::ClearText);
    const bool real = GENERATE(false, true);
    const bool polygon = GENERATE(false, true);
    std::ostringstream stream;
    const std::unique_ptr<cgm::MetafileWriter> writer = cgm::create(stream, encoding);
    writer->vdcType(real ? cgm::VdcType::Real : cgm::VdcType::Integer);
    const std::string before = stream.str();

    if (polygon && real)
        CHECK_THROWS_AS(writer->polygonReal({{0.0, 0.0}, {1.0, 1.0}}), std::invalid_argument);
    else if (polygon)
        CHECK_THROWS_AS(writer->polygon({{0, 0}, {1, 1}}), std::invalid_argument);
    else if (real)
        CHECK_THROWS_AS(writer->polymarkerReal({}), std::invalid_argument);
    else
        CHECK_THROWS_AS(writer->polymarker({}), std::invalid_argument);

    CHECK(stream.str() == before);
}

// disjoint polyline
TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes polymarker", "[binary]")
{
    const std::vector<cgm::Point<int>> points{{11, 12}, {21, 22}};

    writer->polymarker(points);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 4*2);
    REQUIRE(header(str) == OpCode{Primitive, Polymarker, 4*2});
    REQUIRE(i16(str, 2) == 11);
    REQUIRE(i16(str, 4) == 12);
    REQUIRE(i16(str, 6) == 21);
    REQUIRE(i16(str, 8) == 22);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes text", "[binary]")
{
    const char text[]{"Hello, world!"};

    writer->text({10, 11}, cgm::TextFlag::Final, text);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 3*2 + arraySize(text));
    REQUIRE(header(str) == OpCode{Primitive, Text, 3*2 + numOf(text)});
    REQUIRE(i16(str, 2) == 10);
    REQUIRE(i16(str, 4) == 11);
    REQUIRE(i16(str, 6) == static_cast<int>(cgm::TextFlag::Final));
    REQUIRE(unpack(str, 8) == text);
}

// restricted text
// append text
TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes polygon", "[binary]")
{
    const std::vector<cgm::Point<int>> points{{10, 10}, {20, 10}, {20, 20}, {10, 20}};

    writer->polygon(points);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 4*2*2);
    REQUIRE(header(str) == OpCode{Primitive, Polygon, 4*2*2});
}

// polygon set
TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes cell array", "[binary]")
{
    // clang-format off
    std::array<int, 14> cellArray{
        0, 0, 0, 0, 0, 1, 0,
        0, 0, 1, 0, 0, 0, 0};
    // clang-format on

    writer->cellArray({0, 1}, {10, 11}, {20, 21}, 8, 7, 2, cellArray.data());

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2 + 11*2 + 14);
    REQUIRE(header(str) == OpCode{Primitive, CellArray, 31});
    REQUIRE(i16(str, 2) == 11*2 + 14);
    REQUIRE(i16(str, 4) == 0);
    REQUIRE(i16(str, 6) == 1);
    REQUIRE(i16(str, 8) == 10);
    REQUIRE(i16(str, 10) == 11);
    REQUIRE(i16(str, 12) == 20);
    REQUIRE(i16(str, 14) == 21);
    REQUIRE(i16(str, 16) == 7);
    REQUIRE(i16(str, 18) == 2);
    REQUIRE(i16(str, 20) == 8);
    REQUIRE(i16(str, 22) == 1);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary packs indexed cell rows at their selected precision", "[binary][cell-array]")
{
    using namespace std::string_literals;
    struct Case
    {
        int localWidth;
        std::array<int, 6> cells;
        std::string encoded;
    };
    const Case test = GENERATE(
        Case{8, {1, 2, 3, 4, 5, 6},
             "\x41\x3c\x00\x00\x00\x00\x00\x03\x00\x02\x00\x03\x00\x00\x00\x03\x00\x02\x00\x08\x00\x01"
             "\x01\x02\x03\x00\x04\x05\x06\x00"s},
        Case{2, {1, 2, 3, 3, 2, 1},
             "\x41\x38\x00\x00\x00\x00\x00\x03\x00\x02\x00\x03\x00\x00\x00\x03\x00\x02\x00\x02\x00\x01"
             "\x6c\x00\xe4\x00"s},
        Case{0, {256, 257, 258, 259, 260, 261},
             "\x41\x3f\x00\x20\x00\x00\x00\x00\x00\x03\x00\x02\x00\x03\x00\x00\x00\x03\x00\x02\x00\x00\x00\x01"
             "\x01\x00\x01\x01\x01\x02\x01\x03\x01\x04\x01\x05"s},
        Case{16, {256, 257, 258, 259, 260, 261},
             "\x41\x3f\x00\x20\x00\x00\x00\x00\x00\x03\x00\x02\x00\x03\x00\x00\x00\x03\x00\x02\x00\x10\x00\x01"
             "\x01\x00\x01\x01\x01\x02\x01\x03\x01\x04\x01\x05"s});
    CAPTURE(test.localWidth);
    writer->colorIndexPrecisionBinary(16);
    const std::string expected = stream.str() + test.encoded;

    writer->cellArray({0, 0}, {3, 2}, {3, 0}, test.localWidth, 3, 2, test.cells.data());

    requireOutput(expected);
}

// generalized drawing primitive
// rectangle
// circle
// circular arc 3 point
// circular arc 3 point close
// circular arc center
// circular arc center close
// ellipse
// elliptical arc
// elliptical arc close
// line bundle index
TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes line type", "[binary]")
{
    writer->lineType(1);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Attribute, LineType, 2});
    REQUIRE(i16(str, 2) == 1);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes line width", "[binary]")
{
    writer->lineWidth(1.0f);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 4);
    REQUIRE(header(str) == OpCode{Attribute, LineWidth, 4});
    // TODO: validate 16p16 width
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary uses VDC for absolute sizes and real for scaled sizes", "[binary]")
{
    using namespace std::string_literals;
    const bool marker = GENERATE(false, true);
    using WriteSize = void (cgm::MetafileWriter::*)(float);
    const WriteSize write = marker ? static_cast<WriteSize>(&cgm::MetafileWriter::markerSize)
                                  : static_cast<WriteSize>(&cgm::MetafileWriter::lineWidth);
    if (marker)
        writer->markerSizeSpecificationMode(cgm::SpecificationMode::Absolute);
    else
        writer->lineWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    writer->vdcIntegerPrecisionBinary(24);
    setFixedPrecision(32);
    const std::string expected = stream.str()
        + (marker ? "\x50\xe3\x00\x01\x00\x00"s : "\x50\x63\x00\x01\x00\x00"s);

    ((*writer).*write)(256.0f);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary size modes reset for each picture", "[binary]")
{
    using namespace std::string_literals;
    writer->beginPicture("first");
    writer->lineWidthSpecificationMode(cgm::SpecificationMode::Absolute);
    writer->markerSizeSpecificationMode(cgm::SpecificationMode::Absolute);
    writer->endPicture();
    writer->beginPicture("second");
    const std::string expected = stream.str() + "\x50\x64\x00\x01\x80\x00\x50\xe4\x00\x01\x80\x00"s;

    writer->lineWidth(1.5f);
    writer->markerSize(1.5f);

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes line color", "[binary]")
{
    writer->lineColor(6);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Attribute, LineColor, 1});
    REQUIRE(i8(str, 2) == 6);
}

// marker bundle index
TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes marker type", "[binary]")
{
    writer->markerType(6);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Attribute, MarkerType, 2});
    REQUIRE(i16(str, 2) == 6);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes marker size", "[binary]")
{
    writer->markerSize(0.1f);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 4);
    REQUIRE(header(str) == OpCode{Attribute, MarkerSize, 4});
    // TODO validate 16p16 marker size
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes marker color", "[binary]")
{
    writer->markerColor(6);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Attribute, MarkerColor, 1});
    REQUIRE(i8(str, 2) == 6);
}

// text bundle index
TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes text font index", "[binary]")
{
    writer->textFontIndex(6);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Attribute, TextFontIndex, 2});
    REQUIRE(i16(str, 2) == 6);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes text precision", "[binary]")
{
    const cgm::TextPrecision value = GENERATE(
        cgm::TextPrecision::String,
        cgm::TextPrecision::Character,
        cgm::TextPrecision::Stroke);
    CAPTURE(static_cast<int>(value));

    writer->textPrecision(value);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Attribute, TextPrecision, 2});
    REQUIRE(i16(str, 2) == static_cast<int>(value));
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes character expansion factor", "[binary]")
{
    writer->charExpansion(0.1f);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 4);
    REQUIRE(header(str) == OpCode{Attribute, CharExpansion, 4});
    // TODO: validate 16p16 char expansion factor
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes character spacing", "[binary]")
{
    writer->charSpacing(0.1f);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 4);
    REQUIRE(header(str) == OpCode{Attribute, CharSpacing, 4});
    // TODO: validate 16p16 char spacing
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes text color", "[binary]")
{
    writer->textColor(6);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Attribute, TextColor, 1});
    REQUIRE(i8(str, 2) == 6);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes character height", "[binary]")
{
    writer->charHeight(12);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Attribute, CharHeight, 2});
    REQUIRE(i16(str, 2) == 12);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes character orientation", "[binary]")
{
    writer->charOrientation(0, 1, 2, 3);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 4*2);
    REQUIRE(header(str) == OpCode{Attribute, CharOrientation, 4*2});
    REQUIRE(i16(str, 2) == 0);
    REQUIRE(i16(str, 4) == 1);
    REQUIRE(i16(str, 6) == 2);
    REQUIRE(i16(str, 8) == 3);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes text path", "[binary]")
{
    const cgm::TextPath value = GENERATE(
        cgm::TextPath::Right,
        cgm::TextPath::Left,
        cgm::TextPath::Up,
        cgm::TextPath::Down);
    CAPTURE(static_cast<int>(value));

    writer->textPath(value);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Attribute, TextPath, 2});
    REQUIRE(i16(str, 2) == static_cast<int>(value));
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes text alignment", "[binary]")
{
    struct Case
    {
        cgm::HorizAlign horizontal;
        cgm::VertAlign vertical;
        float horizontalOffset;
        float verticalOffset;
    };

    const Case test = GENERATE(
        Case{cgm::HorizAlign::Normal, cgm::VertAlign::Normal, 0.1f, 0.2f},
        Case{cgm::HorizAlign::Left, cgm::VertAlign::Top, 0.0f, 0.0f},
        Case{cgm::HorizAlign::Center, cgm::VertAlign::Cap, 0.0f, 0.0f},
        Case{cgm::HorizAlign::Right, cgm::VertAlign::Half, 0.0f, 0.0f},
        Case{cgm::HorizAlign::Continuous, cgm::VertAlign::Base, 0.0f, 0.0f},
        Case{cgm::HorizAlign::Normal, cgm::VertAlign::Bottom, 0.0f, 0.0f},
        Case{cgm::HorizAlign::Normal, cgm::VertAlign::Continuous, 0.0f, 0.0f});
    CAPTURE(static_cast<int>(test.horizontal), static_cast<int>(test.vertical));

    writer->textAlignment(test.horizontal, test.vertical, test.horizontalOffset, test.verticalOffset);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2*2 + 2*4);
    REQUIRE(header(str) == OpCode{Attribute, TextAlignment, 2*2 + 2*4});
    REQUIRE(i16(str, 2) == static_cast<int>(test.horizontal));
    REQUIRE(i16(str, 4) == static_cast<int>(test.vertical));
    // TODO: verify the alignment offsets encoded as 16.16 fixed-point.
}

// character set index
// alternate character set index
// full bundle index
TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes interior style", "[binary]")
{
    const cgm::InteriorStyle value = GENERATE(
        cgm::InteriorStyle::Hollow,
        cgm::InteriorStyle::Solid,
        cgm::InteriorStyle::Pattern,
        cgm::InteriorStyle::Hatch,
        cgm::InteriorStyle::Empty);
    CAPTURE(static_cast<int>(value));

    writer->interiorStyle(value);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 2);
    REQUIRE(header(str) == OpCode{Attribute, InteriorStyle, 2});
    REQUIRE(i16(str, 2) == static_cast<int>(value));
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes fill color", "[binary]")
{
    writer->fillColor(6);

    const std::string str = stream.str();
    REQUIRE(header(str) == OpCode{Attribute, FillColor, 1});
    REQUIRE(i8(str, 2) == 6);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes hatch index", "[binary]")
{
    writer->hatchIndex(6);

    const std::string str = stream.str();
    REQUIRE(header(str) == OpCode{Attribute, HatchIndex, 2});
    REQUIRE(i16(str, 2) == 6);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes pattern index", "[binary]")
{
    writer->patternIndex(6);

    const std::string str = stream.str();
    REQUIRE(header(str) == OpCode{Attribute, PatternIndex, 2});
    REQUIRE(i16(str, 2) == 6);
}

// edge bundle index
// edge type
// edge width
// edge color
// edge visibility
// fill reference point
// pattern table
// pattern size
TEST_CASE_METHOD(BinaryWriterFixture, "Binary maps normalized colours into the declared component extent", "[binary]")
{
    using namespace std::string_literals;
    writer->colorPrecisionBinary(16);
    writer->colorValueExtent(100, 1100, 200, 2200, 300, 3300);
    const std::string expected = stream.str() + "\x54\x47\x03\x00\x64\x04\xb0\x0c\xe4\x00"s;

    writer->colorTable(3, {{0.0f, 0.5f, 1.0f}});

    requireOutput(expected);
}

TEST_CASE_METHOD(BinaryWriterFixture, "Binary encodes color table", "[binary]")
{
    // TODO: Colors should be specified as integers with suitable representation?
    std::vector<cgm::Color> colors{{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f, 1.0f}};

    writer->colorTable(0, colors);

    const std::string str = stream.str();
    REQUIRE(str.size() == headerLen + 1 + 3*5);
    REQUIRE(header(str) == OpCode{Attribute, ColorTable, 1 + 3*5});
    REQUIRE(u8(str, 2) == 0);
    REQUIRE(u8(str, 3) == 0); REQUIRE(u8(str, 4) == 0); REQUIRE(u8(str, 5) == 0);
    REQUIRE(u8(str, 6) == 255); REQUIRE(u8(str, 7) == 0); REQUIRE(u8(str, 8) == 0);
    REQUIRE(u8(str, 9) == 0); REQUIRE(u8(str, 10) == 255); REQUIRE(u8(str, 11) == 0);
    REQUIRE(u8(str, 12) == 0); REQUIRE(u8(str, 13) == 0); REQUIRE(u8(str, 14) == 255);
    REQUIRE(u8(str, 15) == 255); REQUIRE(u8(str, 16) == 255); REQUIRE(u8(str, 17) == 255);
}

// aspect source flags
// escape
// message
// application data
//----- Addendum 1
// begin segment
// end segment
// name precision
// maximum vdc extent
// segment priority extent
// device viewport
// device viewport specification mode
// device viewport mapping
// line representation
// marker representation
// text representation
// fill representation
// edge representation
// line clipping mode
// marker clipping mode
// edge clipping mode
// begin figure
// end figure
// new region
// save primitive context
// restore primitive context
// circular arc center reversed
// connecting edge
// pick identifier
// copy segment
// inheritance filter
// clip inheritance
// segment transformation
// segment highlighting
// segment display priority
// segment pick priority
