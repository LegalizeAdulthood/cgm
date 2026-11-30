#include <cgm/reader.h>

#include "impl.h"
#include "reader_numeric.h"
#include "raster.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <exception>
#include <initializer_list>
#include <istream>
#include <iterator>
#include <limits>
#include <map>
#include <sstream>
#include <string_view>
#include <type_traits>

namespace cgm
{

ReadError::ReadError(ReadErrorKind kind, ReadLocation location, std::optional<ElementId> element,
    const char *message)
    : std::runtime_error(message), kind(kind), location(location), element(element)
{
}

StructuredDataRecord MetafileReader::decodeStructuredDataRecord(std::string_view encoded) const
{
    throw std::logic_error("Structured data record decoding is not supported");
}

namespace
{

constexpr ClearTextRealPrecision defaultClearVdcRealPrecision{0.0, 1.0, 4};
constexpr BinaryRealPrecision defaultBinaryVdcRealPrecision{RealPrecision::Fixed, 16, 16};

enum class Phase { BeforeBegin, MetafileDescriptor, BetweenPictures, PictureDescriptor, PictureBody, Complete };

enum class ClearKind { Word, String, Comma, LeftParen, RightParen, Terminator };

struct ClearToken
{
    ClearKind kind;
    std::string text;
    bool softSeparator;
    char quote = 0;
};

struct PayloadLocation
{
    std::size_t payloadOffset;
    std::size_t streamOffset;
};

class StreamReader final : public MetafileReader
{
public:
    StreamReader(std::istream &stream, Encoding encoding, std::optional<std::uint8_t> iso2022Final = std::nullopt,
        const ReadLimits &limits = {})
        : m_iso2022Final(iso2022Final), m_limits(limits), m_stream(&stream), m_encoding(encoding)
    {
        if (encoding == Encoding::ClearText)
            m_location = {0, 1, 1};
    }

    StructuredDataRecord decodeStructuredDataRecord(std::string_view encoded) const override;
    std::optional<Element> next() override;

private:
    std::vector<ClearToken> tokenizeSdr(std::string_view encoded) const;
    ApplicationStructureDirectory clearApplicationDirectory(const std::vector<ClearToken> &parameters) const;
    ApplicationStructureDirectory binaryApplicationDirectory(const std::vector<std::uint8_t> &data) const;
    PictureDirectory clearPictureDirectory(const std::vector<ClearToken> &parameters) const;
    PictureDirectory binaryPictureDirectory(const std::vector<std::uint8_t> &data) const;
    std::uint32_t directoryLocation(const ClearToken &token, DirectoryLocationType type) const;
    SymbolLibraries clearSymbolLibraries(const std::vector<ClearToken> &parameters);
    SymbolLibraries binarySymbolLibraries(const std::vector<std::uint8_t> &data);
    SymbolLibraries symbolLibraries(std::vector<std::string> names);
    SymbolLibraryIndex symbolLibrary(std::int64_t index) const;
    Element clearSymbolAttribute(int id, const std::vector<ClearToken> &parameters) const;
    Element binarySymbolAttribute(int id, const std::vector<std::uint8_t> &data) const;
    SymbolSize symbolSize(SymbolScale scale, NumericOperand height, NumericOperand width) const;
    SymbolOrientation symbolOrientation(const std::array<VdcPoint, 2> &vectors) const;
    FontProperties clearFontProperties(const std::vector<ClearToken> &parameters) const;
    FontProperties binaryFontProperties(const std::vector<std::uint8_t> &data) const;
    GlyphMapping clearGlyphMapping(const std::vector<ClearToken> &parameters);
    GlyphMapping binaryGlyphMapping(const std::vector<std::uint8_t> &data);
    void checkGlyphSource(std::int64_t source) const;
    std::size_t glyphCodeWidth(std::int64_t octets) const;
    GlyphMapping acceptGlyphMapping(GlyphMapping mapping);
    std::vector<GlyphRun> clearGlyphAssociations(std::string_view payload, std::size_t octets) const;
    std::vector<GlyphRun> binaryGlyphAssociations(const StructuredDataRecord &record, std::size_t octets) const;
    StructuredDataRecord clearSdr(std::string_view encoded, char outerQuote, std::size_t depth) const;
    StructuredDataRecord binarySdr(std::string_view encoded, std::size_t depth) const;
    SdrValue clearSdrOperand(SdrType type, const std::vector<ClearToken> &tokens,
        std::size_t &position, char outerQuote, std::size_t depth) const;
    SdrValue binarySdrOperand(SdrType type, const std::vector<std::uint8_t> &data,
        std::size_t &position, std::size_t depth) const;
    SdrType sdrType(std::int64_t ordinal) const;
    std::size_t sdrCount(std::int64_t count, std::size_t remaining) const;
    void readIso2022Escape(std::uint8_t expected);
    void clearCodingBoundary();
    EndMetafile clearEndMetafile(const std::vector<ClearToken> &parameters);
    std::optional<std::uint8_t> m_iso2022Final;
    ReadLimits m_limits;
    std::optional<std::size_t> m_clearElementStart;
    Element nextBinary();
    std::optional<Element> nextClear();
    MetafileDefaultsReplacement clearDefaults(const std::vector<ClearToken> &parameters);
    MetafileDefaultsReplacement binaryDefaults(const std::vector<std::uint8_t> &data, const std::vector<PayloadLocation> &locations);
    void enterDefaults();
    MetafileDefaultsReplacement finishDefaults(std::shared_ptr<MetafileDefaultElements> payload);
    VdcExtent pictureExtent(VdcRectangle corners);
    ClipRectangle pictureClipRectangle(VdcRectangle corners);
    ColorTable clearColorTable(const std::vector<ClearToken> &parameters) const;
    PatternTable clearPatternTable(const std::vector<ClearToken> &parameters) const;
    PatternTable binaryPatternTable(const std::vector<std::uint8_t> &data) const;
    int patternTableIndex(std::int64_t value) const;
    int effectiveTileColorWidth(std::uint32_t precision) const;
    int rasterColorBits(int width) const;
    CellArray clearCellArray(const std::vector<ClearToken> &parameters) const;
    ColorGrid clearRasterGrid(const std::vector<ClearToken> &parameters, std::size_t &position) const;
    ColorValue clearColorOperand(const std::vector<ClearToken> &parameters, std::size_t &position,
        std::uint32_t limit) const;
    void expandRasterRuns(ColorGrid &grid, const std::vector<ColorRun> &runs) const;
    CellArray binaryCellArray(const std::vector<std::uint8_t> &data) const;
    void binaryCellRuns(RasterBitReader &bits, ColorGrid &grid, int width) const;
    void binaryRasterHeader(const std::vector<std::uint8_t> &data, std::size_t &position,
        ColorGrid &grid, int &width) const;
    ColorTable binaryColorTable(const std::vector<std::uint8_t> &data) const;
    void validateColorTableSize(ColorIndex startIndex, std::size_t count, std::uint32_t limit) const;
    Element clearColorDescriptor(int id, const std::vector<ClearToken> &parameters);
    Element binaryColorDescriptor(int id, const std::vector<std::uint8_t> &data);
    ColorCalibration clearColorCalibration(const std::vector<ClearToken> &parameters) const;
    ColorCalibration binaryColorCalibration(const std::vector<std::uint8_t> &data) const;
    std::size_t calibrationCount(std::int64_t count, std::size_t available) const;
    ColorCalibrationSelection calibrationSelection(std::int64_t selection) const;
    ColorModel setColorModel(std::int64_t ordinal);
    DirectColor clearDirectColor(const std::vector<ClearToken> &parameters, std::size_t &position, std::uint32_t limit) const;
    DirectColor clearDirectColor(const std::vector<ClearToken> &parameters, std::size_t &position) const;
    DirectColor binaryDirectColor(const std::vector<std::uint8_t> &data, std::size_t &position) const;
    std::uint32_t clearUnsignedColor(const ClearToken &token, std::uint32_t limit) const;
    ColorIndex clearColorIndex(const ClearToken &token) const;
    ColorIndex binaryColorIndex(const std::vector<std::uint8_t> &data, std::size_t &position) const;
    ColorMode clearColorMode(const std::vector<ClearToken> &parameters);
    ColorMode binaryColorMode(const std::vector<std::uint8_t> &data);
    BackgroundColor clearBackgroundColor(const std::vector<ClearToken> &parameters) const;
    BackgroundColor binaryBackgroundColor(const std::vector<std::uint8_t> &data) const;
    ColorAttribute clearColorAttribute(ColorAttributeKind kind, const std::vector<ClearToken> &parameters) const;
    ColorAttribute binaryColorAttribute(ColorAttributeKind kind, const std::vector<std::uint8_t> &data) const;
    TextElement clearText(const std::vector<ClearToken> &parameters);
    TextElement binaryText(const std::vector<std::uint8_t> &data);
    RestrictedText clearRestrictedText(const std::vector<ClearToken> &parameters);
    RestrictedText binaryRestrictedText(const std::vector<std::uint8_t> &data);
    AppendText clearTextPiece(const std::vector<ClearToken> &parameters, std::size_t position);
    AppendText binaryTextPiece(const std::vector<std::uint8_t> &data, std::size_t position);
    NumericOperand clearVdcOperand(const ClearToken &token) const;
    NumericOperand binaryVdcOperand(const std::vector<std::uint8_t> &data, std::size_t &position) const;
    void validateTextExtents(const NumericOperand &width, const NumericOperand &height) const;
    VdcPoint clearVdcPoint(const std::vector<ClearToken> &parameters, std::size_t &position,
        bool allowGrouped) const;
    VdcPoint binaryVdcPoint(const std::vector<std::uint8_t> &data, std::size_t &position) const;
    CharacterHeight clearCharacterHeight(const std::vector<ClearToken> &parameters) const;
    CharacterHeight binaryCharacterHeight(const std::vector<std::uint8_t> &data) const;
    template<std::size_t count>
    std::array<VdcPoint, count> clearAttributePoints(const std::vector<ClearToken> &parameters,
        bool allowGrouped) const;
    template<std::size_t count>
    std::array<VdcPoint, count> binaryAttributePoints(const std::vector<std::uint8_t> &data) const;
    CharacterOrientation clearCharacterOrientation(const std::vector<ClearToken> &parameters) const;
    CharacterOrientation binaryCharacterOrientation(const std::vector<std::uint8_t> &data) const;
    void clearPointSeparator(const std::vector<ClearToken> &parameters, std::size_t &position) const;
    template<typename Coordinate, typename ReadCoordinate>
    Point<Coordinate> clearPoint(const std::vector<ClearToken> &parameters, std::size_t &position,
        ReadCoordinate readCoordinate, bool allowGrouped = true) const;
    int readCharacter(bool consume);
    unsigned int peek();
    bool skipClearSpace();
    ClearToken clearToken();
    std::string clearString(std::vector<ClearToken> &parameters) const;
    const ClearToken &clearOperand(const std::vector<ClearToken> &parameters,
        std::size_t &position, bool separator) const;
    std::int64_t clearInteger(const ClearToken &token) const;
    std::int64_t clearSingleInteger(const std::vector<ClearToken> &parameters) const;
    int clearEnumeration(const ClearToken &token, std::initializer_list<std::string_view> names) const;
    int binaryEnumeration(std::int64_t value, int maximum) const;
    const ClearToken &clearSingleOperand(const std::vector<ClearToken> &parameters) const;
    GeneralizedDrawingPrimitive clearGdp(const std::vector<ClearToken> &parameters) const;
    GeneralizedDrawingPrimitive binaryGdp(const std::vector<std::uint8_t> &data) const;
    Element clearExternal(int elementClass, int id, const std::vector<ClearToken> &parameters) const;
    Element binaryExternal(int elementClass, int id, const std::vector<std::uint8_t> &data) const;
    std::string clearTrailingString(const std::vector<ClearToken> &parameters, std::size_t position) const;
    std::string clearQuotedOperand(const std::vector<ClearToken> &parameters, std::size_t &position) const;
    FontListDescriptor clearFontList(const std::vector<ClearToken> &parameters);
    FontListDescriptor binaryFontList(const std::vector<std::uint8_t> &data);
    CharacterSetList clearCharacterSetList(const std::vector<ClearToken> &parameters);
    CharacterSetList binaryCharacterSetList(const std::vector<std::uint8_t> &data);
    AspectSourceFlags clearAspectSourceFlags(const std::vector<ClearToken> &parameters) const;
    AspectSourceFlags binaryAspectSourceFlags(const std::vector<std::uint8_t> &data) const;
    std::int64_t attributeIndex(std::int64_t value, bool positive) const;
    ClearTextIntegerRange clearIntegerRange(const std::vector<ClearToken> &parameters) const;
    double clearReal(const ClearToken &token) const;
    double clearGeneralReal(const ClearToken &token) const;
    RealOperand binaryGeneralReal(const std::vector<std::uint8_t> &data) const;
    InterpolatedInterior clearInterpolation(const std::vector<ClearToken> &parameters) const;
    InterpolatedInterior binaryInterpolation(const std::vector<std::uint8_t> &data) const;
    std::size_t interpolationStages(InterpolationStyle style, std::int64_t count, std::size_t remaining) const;
    void validateInterpolation(const InterpolatedInterior &interior) const;
    TextScoreType clearTextScore(const std::vector<ClearToken> &parameters) const;
    TextScoreType binaryTextScore(const std::vector<std::uint8_t> &data) const;
    int textScoreIndex(std::int64_t type) const;
    Element clearStroke(int id, const std::vector<ClearToken> &parameters) const;
    Element binaryStroke(int id, const std::vector<std::uint8_t> &data) const;
    Element strokeIndexes(int id, std::int64_t first, std::int64_t second) const;
    Element strokeReal(int id, RealOperand value) const;
    Element textRealAttribute(int id, RealOperand value) const;
    TextAlignment clearTextAlignment(const std::vector<ClearToken> &parameters) const;
    TextAlignment binaryTextAlignment(const std::vector<std::uint8_t> &data) const;
    ClearTextRealPrecision clearRealPrecision(const std::vector<ClearToken> &parameters) const;
    VdcType clearVdcType(const std::vector<ClearToken> &parameters);
    VdcPointList clearPointList(const std::vector<ClearToken> &parameters, std::size_t minimum,
        bool incremental = false) const;
    VdcPointList clearPointList(const std::vector<ClearToken> &parameters, std::size_t minimum,
        bool incremental, std::size_t start, std::size_t end) const;
    std::int64_t addDelta(std::int64_t value, std::int64_t delta) const;
    RealVdcCoordinate addDelta(const RealVdcCoordinate &value, const RealVdcCoordinate &delta) const;
    template<typename Coordinate>
    Point<Coordinate> applyDelta(const Point<Coordinate> &point, const Point<Coordinate> &delta) const;
    PolygonSet clearPolygonSet(const std::vector<ClearToken> &parameters, bool incremental) const;
    PolygonSet binaryPolygonSet(const std::vector<std::uint8_t> &data) const;
    PolygonSet polygonSet(std::vector<FlaggedVdcPoint> vertices) const;
    Element clearSpline(int id, const std::vector<ClearToken> &parameters) const;
    Element binarySpline(int id, const std::vector<std::uint8_t> &data) const;
    template<typename ReadPoint, typename ReadReal>
    Element readSpline(int id, int order, int count, ReadPoint point, ReadReal real) const;
    void validateSplineCounts(std::int64_t order, std::int64_t count, std::size_t remaining,
        std::size_t pointSize, std::size_t realSize, bool rational) const;
    PolyBezier clearBezier(const std::vector<ClearToken> &parameters) const;
    PolyBezier binaryBezier(const std::vector<std::uint8_t> &data) const;
    PolyBezier bezier(std::int64_t continuity, VdcPointList points) const;
    Element clearArc(int id, const std::vector<ClearToken> &parameters) const;
    Element binaryArc(int id, const std::vector<std::uint8_t> &data) const;
    template<typename ReadPoint, typename ReadRadius, typename ReadClosure>
    Element readArc(int id, ReadPoint readPoint, ReadRadius readRadius, ReadClosure readClosure) const;
    void validateArcVectors(const VdcPoint &startVector, const VdcPoint &endVector) const;
    Circle clearCircle(const std::vector<ClearToken> &parameters) const;
    Circle binaryCircle(const std::vector<std::uint8_t> &data) const;
    Ellipse ellipse(const std::array<VdcPoint, 3> &points) const;
    void validateRadius(const NumericOperand &radius) const;
    static std::size_t minimumPrimitivePoints(int id);
    Element pointPrimitive(int id, VdcPointList points) const;
    VdcRectangle rectangle(VdcPointList points) const;
    VdcRectangle defaultClipRectangle() const;
    Element clearTransparencyControl(int id, const std::vector<ClearToken> &parameters);
    Element binaryTransparencyControl(int id, const std::vector<std::uint8_t> &data);
    ClippingModeControl setClippingMode(int id, ClippingMode mode);
    ClipIndicator clearClipIndicator(const std::vector<ClearToken> &parameters);
    ClipIndicator binaryClipIndicator(const std::vector<std::uint8_t> &data);
    SizeSpecification setSizeMode(int id, SpecificationMode mode);
    SizeSpecification clearSizeMode(int id, const std::vector<ClearToken> &parameters);
    AttributeSize clearSize(SizeAttribute attribute, const std::vector<ClearToken> &parameters) const;
    AttributeSize binarySize(SizeAttribute attribute, const std::vector<std::uint8_t> &data) const;
    AttributeSize size(SizeAttribute attribute, NumericOperand value) const;
    RealVdcCoordinate binaryReal(const std::vector<std::uint8_t> &data, std::size_t &position,
        BinaryRealPrecision precision) const;
    Element clearTextOrFillBundle(int id, const std::vector<ClearToken> &parameters) const;
    Element binaryTextOrFillBundle(int id, const std::vector<std::uint8_t> &data) const;
    HatchStyleDefinition clearHatchDefinition(const std::vector<ClearToken> &parameters) const;
    HatchStyleDefinition binaryHatchDefinition(const std::vector<std::uint8_t> &data) const;
    GeometricPatternDefinition clearGeometricPattern(const std::vector<ClearToken> &parameters) const;
    GeometricPatternDefinition binaryGeometricPattern(const std::vector<std::uint8_t> &data) const;
    void validateGeometricPattern(const GeometricPatternDefinition &pattern) const;
    std::size_t hatchLineCount(std::int64_t count, std::size_t available) const;
    void validateHatch(const HatchStyleDefinition &definition) const;
    LineAndEdgeTypeDefinition clearLineDefinition(const std::vector<ClearToken> &parameters) const;
    LineAndEdgeTypeDefinition binaryLineDefinition(const std::vector<std::uint8_t> &data) const;
    void validateLineDefinition(const LineAndEdgeTypeDefinition &definition) const;
    Element clearBundle(SizeAttribute attribute, const std::vector<ClearToken> &parameters) const;
    Element binaryBundle(SizeAttribute attribute, const std::vector<std::uint8_t> &data) const;
    Element bundle(std::int64_t index, std::int64_t type, const AttributeSize &size, const ColorValue &color) const;
    NumericOperand clearSizeOperand(SizeAttribute attribute, const ClearToken &token) const;
    NumericOperand binarySizeOperand(SizeAttribute attribute, const std::vector<std::uint8_t> &data,
        std::size_t &position) const;
    std::uint32_t clearPictureColorLimit() const;
    ColorValue binaryColorOperand(const std::vector<std::uint8_t> &data, std::size_t &position) const;
    DeviceViewport clearViewport(const std::vector<ClearToken> &parameters) const;
    DeviceViewport binaryViewport(const std::vector<std::uint8_t> &data) const;
    DeviceViewportSpecification clearViewportMode(const std::vector<ClearToken> &parameters);
    DeviceViewportSpecification binaryViewportMode(const std::vector<std::uint8_t> &data);
    DeviceViewportMapping clearViewportMapping(const std::vector<ClearToken> &parameters) const;
    DeviceViewportMapping binaryViewportMapping(const std::vector<std::uint8_t> &data) const;
    PictureScaling clearScaling(const std::vector<ClearToken> &parameters) const;
    PictureScaling binaryScaling(const std::vector<std::uint8_t> &data) const;
    double binaryFloating(const std::vector<std::uint8_t> &data, std::size_t &position, int width) const;
    template<typename Coordinate, typename ReadCoordinate>
    std::vector<Point<Coordinate>> clearPoints(const std::vector<ClearToken> &parameters,
        ReadCoordinate readCoordinate, bool incremental, std::size_t start, std::size_t end) const;
    RealVdcCoordinate clearRealVdcCoordinate(const ClearToken &token) const;
    std::int64_t clearVdcCoordinate(const ClearToken &token) const;
    MetafileElementList clearElementList(std::string_view names) const;
    std::uint64_t binaryBits(const std::vector<std::uint8_t> &data,
        std::size_t &position, int width) const;
    std::int64_t binaryInteger(const std::vector<std::uint8_t> &data,
        std::size_t &position, int width) const;
    std::int64_t binarySingleInteger(const std::vector<std::uint8_t> &data, int width) const;
    BinaryIntegerPrecision binaryIntegerPrecision(const std::vector<std::uint8_t> &data) const;
    BinaryRealPrecision binaryRealPrecision(const std::vector<std::uint8_t> &data) const;
    VdcType binaryVdcType(const std::vector<std::uint8_t> &data);
    VdcIntegerPrecision binaryVdcIntegerPrecision(const std::vector<std::uint8_t> &data);
    VdcPointList binaryPointList(const std::vector<std::uint8_t> &data, std::size_t minimum) const;
    VdcPointList binaryPointList(const std::vector<std::uint8_t> &data, std::size_t minimum,
        std::size_t start, std::size_t end) const;
    int binaryVdcWidth() const;
    template<typename Coordinate, typename ReadCoordinate>
    std::vector<Point<Coordinate>> binaryPoints(std::size_t start, std::size_t end,
        int coordinateWidth, std::size_t minimum, ReadCoordinate readCoordinate) const;
    RealVdcCoordinate binaryRealVdcCoordinate(const std::vector<std::uint8_t> &data,
        std::size_t &position) const;
    MetafileElementList binaryElementList(const std::vector<std::uint8_t> &data) const;
    Element primitiveContext(int id, std::int64_t name);
    PickIdentifier pickIdentifier(std::int64_t name);
    std::map<std::int64_t, PrimitiveControlState> m_pictureContexts;
    std::map<std::int64_t, PrimitiveControlState> m_segmentContexts;
    std::int64_t clearName(const ClearToken &token) const;
    std::int64_t binaryName(const std::vector<std::uint8_t> &data, std::size_t &position) const;
    SegmentTransform clearSegmentMatrix(const std::vector<ClearToken> &parameters, std::size_t &position) const;
    SegmentTransform binarySegmentMatrix(const std::vector<std::uint8_t> &data, std::size_t &position) const;
    Element clearSegmentAttribute(int id, const std::vector<ClearToken> &parameters) const;
    Element binarySegmentAttribute(int id, const std::vector<std::uint8_t> &data) const;
    Element segmentPriority(int id, std::int64_t name, std::int64_t value) const;
    void validateSegmentAttribute(int id, std::int64_t name) const;
    Element clearSegmentControl(int id, const std::vector<ClearToken> &parameters) const;
    Element binarySegmentControl(int id, const std::vector<std::uint8_t> &data) const;
    void validateSegmentReference(std::int64_t name) const;
    BeginSegment beginSegment(std::int64_t name);
    EndSegment endSegment(bool hasParameters);
    SegmentPriorityExtent segmentPriorityExtent(std::int64_t minimum, std::int64_t maximum) const;
    BeginProtectionRegion beginProtectionRegion(std::int64_t index);
    EndProtectionRegion endProtectionRegion(bool hasParameters);
    ProtectionRegionIndicator protectionRegion(std::int64_t index, std::int64_t mode) const;
    Element clearTile(int id, const std::vector<ClearToken> &parameters) const;
    Element binaryTile(int id, const std::vector<std::uint8_t> &data) const;
    TileCompression tileCompression(std::int64_t value) const;
    TileBitstream clearTileBits(const std::vector<ClearToken> &parameters, std::size_t position) const;
    void finishTile(TilePayload &payload, const TileColorFormat &format, unsigned alignment) const;
    BeginApplicationStructure clearApplication(const std::vector<ClearToken> &parameters);
    BeginApplicationStructure binaryApplication(const std::vector<std::uint8_t> &data);
    ApplicationStructureAttribute clearApplicationAttribute(const std::vector<ClearToken> &parameters) const;
    ApplicationStructureAttribute binaryApplicationAttribute(const std::vector<std::uint8_t> &data) const;
    BeginApplicationStructure beginApplication(std::string identifier, std::string type, ApplicationInheritance inheritance);
    BeginApplicationStructureBody beginApplicationBody(bool hasParameters) const;
    EndApplicationStructure endApplication(bool hasParameters);
    BeginTileArray clearTileArray(const std::vector<ClearToken> &parameters);
    BeginTileArray binaryTileArray(const std::vector<std::uint8_t> &data);
    BeginTileArray beginTileArray(TileArrayDefinition definition);
    EndTileArray endTileArray(bool hasParameters);
    template<typename ReadInteger, typename ReadReal>
    TileArrayDefinition readTileArray(VdcPoint position, TilePathDirection path, TileLineDirection line,
        ReadInteger integer, ReadReal real) const;
    Element figureElement(bool hasParameters);
    Element compoundElement(bool hasParameters);
    void validatePlacement();
    void requireDescriptor() const;
    BeginMetafile beginMetafile(std::string identifier);
    EndMetafile endMetafile(bool hasParameters);
    BeginPicture beginPicture(std::string identifier);
    BeginPictureBody beginPictureBody(bool hasParameters);
    EndPicture endPicture(bool hasParameters);
    MetafileVersion metafileVersion(std::int64_t version);
    MetafileElementList metafileElementList(MetafileElementList list);
    unsigned int octet();
    std::string binaryString(const std::vector<std::uint8_t> &data) const;
    std::string binaryString(const std::vector<std::uint8_t> &data, std::size_t &position) const;
    unsigned int binaryWord();
    [[noreturn]] void fail(ReadErrorKind kind, const char *message) const;

    std::istream *m_stream;
    Encoding m_encoding;
    bool m_afterCarriageReturn = false;
    ReadLocation m_location;
    std::optional<ElementId> m_element;
    std::exception_ptr m_failure;
    Phase m_phase = Phase::BeforeBegin;
    SegmentState m_segments;
    int m_namePrecision = 16;
    ClearTextIntegerRange m_nameRange{-32767, 32767};
    std::optional<TileArrayDefinition> m_tileArray;
    std::uint64_t m_tilesRemaining = 0;
    PrimitiveScope m_primitiveScope = PrimitiveScope::None;
    bool m_textOpen = false;
    bool m_hasVersion = false;
    bool m_hasElementList = false;
    int m_metafileVersion = 0;
    int m_requiredMetafileVersion = 1;
    int m_integerWidth = 16;
    int m_colorWidth = 8;
    int m_colorIndexWidth = 8;
    std::uint32_t m_colorComponentLimit = 255;
    std::uint32_t m_colorIndexLimit = 127;
    std::uint32_t m_maxColorIndex = defaultMaximumColorIndex;
    int m_scalingWidth = 32;
    BinaryRealPrecision m_generalRealPrecision = defaultBinaryVdcRealPrecision;
    ClearTextRealPrecision m_generalClearRealPrecision{-32767.0, 32767.0, 4};
    int m_indexWidth = 16;
    std::size_t m_symbolLibraryCount = 0;
    std::size_t m_fontCount = 0;
    std::size_t m_characterSetCount = 0;
    std::set<std::int64_t> m_glyphIndices;
    ColorModel m_colorModel = ColorModel::RGB;
    bool m_hasColorModel = false;
    bool m_hasColorExtent = false;
    VdcType m_vdcType = VdcType::Integer;
    struct PictureState
    {
        int integerWidth = 16;
        BinaryRealPrecision realPrecision = defaultBinaryVdcRealPrecision;
        ClearTextRealPrecision clearRealPrecision = defaultClearVdcRealPrecision;
        ClearTextIntegerRange integerRange{-32767, 32767};
        ColorMode colorMode = ColorMode::Indexed;
        DeviceViewportMode viewportMode = DeviceViewportMode::Fraction;
        std::array<SpecificationMode, 4> sizeModes{SpecificationMode::Scaled,
            SpecificationMode::Scaled, SpecificationMode::Scaled, SpecificationMode::Absolute};
        bool clippingEnabled = true;
        ClippingModes clippingModes;
        std::optional<ColorValue> auxiliaryColor;
        bool transparentBackground = true;
        std::optional<std::int64_t> pickIdentifier;
        std::optional<VdcRectangle> clipRectangle;
        std::optional<VdcRectangle> extent;
    };
    ApplicationScopes m_applications;
    ApplicationContexts<PictureState> m_applicationContext;
    PictureState m_picture;
    PictureState m_defaultPicture;
    bool m_inDefaults = false;
};

[[noreturn]] void StreamReader::fail(ReadErrorKind kind, const char *message) const
{
    throw ReadError(kind, m_location, m_element, message);
}

int StreamReader::readCharacter(bool consume)
{
    int value = std::char_traits<char>::eof();
    try
    {
        value = consume ? m_stream->get() : m_stream->peek();
    }
    catch (...)
    {
        if (m_stream->good())
            fail(ReadErrorKind::IoFailure, "CGM stream raised an exception");
    }
    if (m_stream->fail() || value == std::char_traits<char>::eof())
    {
        if (!m_stream->bad() && m_stream->eof())
            fail(ReadErrorKind::Truncated, "Incomplete CGM command");
        fail(ReadErrorKind::IoFailure, "CGM stream read failed");
    }

    return value;
}

unsigned int StreamReader::peek()
{
    return static_cast<unsigned char>(readCharacter(false));
}

unsigned int StreamReader::octet()
{
    if (m_clearElementStart && m_location.offset - *m_clearElementStart >= m_limits.elementBytes)
        fail(ReadErrorKind::LimitExceeded, "Clear-text element exceeds the byte limit");
    const unsigned int value = static_cast<unsigned char>(readCharacter(true));
    ++m_location.offset;
    if (m_encoding == Encoding::ClearText)
    {
        if (value == '\r' || value == '\n')
        {
            if (value == '\r' || !m_afterCarriageReturn)
                ++m_location.line;
            m_location.column = 1;
        }
        else
            ++m_location.column;
        m_afterCarriageReturn = value == '\r';
    }
    return value;
}

bool isClearSpace(unsigned int value)
{
    return std::string_view(" \b\t\r\n\v\f").find(static_cast<char>(value)) != std::string_view::npos;
}

bool isClearNull(unsigned int value)
{
    return value == '_' || value == '$';
}

char upperAscii(unsigned int value)
{
    return static_cast<char>(value >= 'a' && value <= 'z' ? value - 'a' + 'A' : value);
}

bool StreamReader::skipClearSpace()
{
    bool separated = false;
    for (;;)
    {
        const unsigned int value = peek();
        if (isClearNull(value))
            octet();
        else if (isClearSpace(value))
        {
            octet();
            separated = true;
        }
        else if (value == '%')
        {
            octet();
            while (octet() != '%')
            {
            }
            separated = true;
        }
        else
            return separated;
    }
}

ClearToken StreamReader::clearToken()
{
    const bool separated = skipClearSpace();
    const unsigned int first = peek();
    switch (first)
    {
    case ';':
    case '/':
        octet();
        return {ClearKind::Terminator, {}, separated};
    case ',':
        octet();
        return {ClearKind::Comma, {}, separated};
    case '(':
        octet();
        return {ClearKind::LeftParen, {}, separated};
    case ')':
        octet();
        return {ClearKind::RightParen, {}, separated};
    case '\'':
    case '"':
    {
        octet();
        std::string text;
        for (;;)
        {
            const unsigned int value = octet();
            if (value == first)
            {
                if (peek() != first)
                    return {ClearKind::String, std::move(text), separated, static_cast<char>(first)};
                octet();
            }
            text.push_back(static_cast<char>(value));
        }
    }
    default:
    {
        std::string text;
        for (unsigned int value = first; !isClearSpace(value) &&
            std::string_view("%;/,()'\"").find(static_cast<char>(value)) == std::string_view::npos;
            value = peek())
        {
            octet();
            if (!isClearNull(value))
                text.push_back(upperAscii(value));
        }
        return {ClearKind::Word, std::move(text), separated};
    }
    }
}

bool isArc(int id)
{
    return id == Circ_3 || id == Circ_3_Close || id == Circ_Centre || id == Circ_C_Close
        || id == Circ_C_Reversed || id == Ellip_Arc || id == El_Arc_Close
        || id == HyperbolicArcId || id == ParabolicArcId;
}

std::optional<SizeAttribute> bundleSizeAttribute(int id)
{
    switch (id)
    {
    case LRep: return SizeAttribute::LineWidth;
    case MRep: return SizeAttribute::MarkerSize;
    case ERep: return SizeAttribute::EdgeWidth;
    default: return std::nullopt;
    }
}

std::optional<SizeAttribute> sizeAttribute(int id)
{
    if (id == LWidth)
        return SizeAttribute::LineWidth;
    if (id == MSize)
        return SizeAttribute::MarkerSize;
    if (id == EdWidth)
        return SizeAttribute::EdgeWidth;
    return std::nullopt;
}

std::optional<BundleKind> bundleKind(int id)
{
    switch (id)
    {
    case LBIndex: return BundleKind::Line;
    case MBIndex: return BundleKind::Marker;
    case TBIndex: return BundleKind::Text;
    case FillBIndex: return BundleKind::Fill;
    case EdBIndex: return BundleKind::Edge;
    default: return std::nullopt;
    }
}

std::optional<TypeAttributeKind> typeAttributeKind(int id)
{
    switch (id)
    {
    case LType: return TypeAttributeKind::Line;
    case MType: return TypeAttributeKind::Marker;
    case EType: return TypeAttributeKind::Edge;
    default: return std::nullopt;
    }
}

std::optional<ColorAttributeKind> colorAttributeKind(int id)
{
    switch (id)
    {
    case LColour: return ColorAttributeKind::Line;
    case MColour: return ColorAttributeKind::Marker;
    case TColour: return ColorAttributeKind::Text;
    case FillColour: return ColorAttributeKind::Fill;
    case EdColour: return ColorAttributeKind::Edge;
    default: return std::nullopt;
    }
}

bool isColorDescriptor(int id)
{
    return id == ColPrec || id == CIndPrec || id == MaxCInd || id == CVExtent || id == ColorModelId;
}

std::optional<ElementId> clearTextElementListId(std::string_view name);

void StreamReader::readIso2022Escape(std::uint8_t expected)
{
    if (octet() != iso2022Escape || octet() != '%' || octet() != expected)
        fail(ReadErrorKind::Unsupported, "Unsupported ISO 2022 clear-text coding environment");
}

void StreamReader::clearCodingBoundary()
{
    if (!m_iso2022Final)
        return;
    if (m_phase == Phase::BeforeBegin)
    {
        readIso2022Escape(*m_iso2022Final);
    }
    else if (m_phase == Phase::BetweenPictures)
    {
        skipClearSpace();
        if (peek() == iso2022Escape)
        {
            readIso2022Escape(iso2022Return);
            skipClearSpace();
            readIso2022Escape(*m_iso2022Final);
        }
    }
}

EndMetafile StreamReader::clearEndMetafile(const std::vector<ClearToken> &parameters)
{
    if (m_iso2022Final)
    {
        skipClearSpace();
        readIso2022Escape(iso2022Return);
    }
    return endMetafile(!parameters.empty());
}

std::optional<Element> StreamReader::nextClear()
{
    m_element.reset();
    m_clearElementStart.reset();
    clearCodingBoundary();
    skipClearSpace();
    m_clearElementStart = m_location.offset;
    const ClearToken name = clearToken();
    if (name.kind != ClearKind::Word)
        fail(ReadErrorKind::Malformed, "Expected a clear-text element name");
    if (name.text == "ENDMFDEFAULTS")
    {
        if (!m_inDefaults || clearToken().kind != ClearKind::Terminator)
            fail(ReadErrorKind::Malformed, "Unexpected END METAFILE DEFAULTS");
        return std::nullopt;
    }
    const bool incremental = name.text.compare(0, 4, "INCR") == 0;
    m_element = incremental ? clearTextElementListId(name.text) : clearTextElementId(name.text);
    if (!m_element)
        fail(ReadErrorKind::Unsupported, "Unsupported CGM command");
    validatePlacement();

    std::vector<ClearToken> parameters;
    for (ClearToken token = clearToken(); token.kind != ClearKind::Terminator; token = clearToken())
    {
        if (parameters.size() == m_limits.clearTokens)
            fail(ReadErrorKind::LimitExceeded, "Clear-text element exceeds the token limit");
        parameters.push_back(std::move(token));
    }
    m_clearElementStart.reset();

    const int id = m_element->elementId;
    if (m_element->elementClass == 0)
    {
        switch (id)
        {
        case B_Mf: return beginMetafile(clearString(parameters));
        case E_Mf: return clearEndMetafile(parameters);
        case B_ProtRegion: return beginProtectionRegion(clearSingleInteger(parameters));
        case B_Application: return clearApplication(parameters);
        case B_ApplicationBody: return beginApplicationBody(!parameters.empty());
        case E_Application: return endApplication(!parameters.empty());
        case B_TileArray: return clearTileArray(parameters);
        case E_TileArray: return endTileArray(!parameters.empty());
        case E_ProtRegion: return endProtectionRegion(!parameters.empty());
        case B_Seg: return beginSegment(clearName(clearSingleOperand(parameters)));
        case E_Seg: return endSegment(!parameters.empty());
        case B_Pic: return beginPicture(clearString(parameters));
        case B_Pic_Body: return beginPictureBody(!parameters.empty());
        case E_Pic: return endPicture(!parameters.empty());
        }
    }
    if (m_element->elementClass == 1)
    {
        switch (id)
        {
        case MfVersion:
            if (parameters.size() != 1)
                fail(ReadErrorKind::Malformed, "Expected one METAFILE VERSION parameter");
            return metafileVersion(clearInteger(parameters.front()));
        case MfDescrip:
            return MetafileDescription{clearString(parameters)};
        case vdcType:
            return clearVdcType(parameters);
        case IntPrec:
            return IntegerPrecision{clearIntegerRange(parameters)};
        case IndexPrec:
            return IndexPrecision{clearIntegerRange(parameters)};
        case RealPrec:
            m_generalClearRealPrecision = clearRealPrecision(parameters);
            return GeneralRealPrecision{m_generalClearRealPrecision};
        case MfElList:
            return metafileElementList(clearElementList(clearString(parameters)));
        case NamePrec:
        {
            m_nameRange = clearIntegerRange(parameters);
            return NamePrecision{m_nameRange};
        }
        case SegPriExt:
        {
            const ClearTextIntegerRange extent = clearIntegerRange(parameters);
            return segmentPriorityExtent(extent.minimum, extent.maximum);
        }
        case MfDefRep:
            return clearDefaults(parameters);
        case FontList:
            return clearFontList(parameters);
        case CharList:
            return clearCharacterSetList(parameters);
        case CharAnnounce:
            return static_cast<CharCodeAnnouncer>(clearEnumeration(clearSingleOperand(parameters),
                {"BASIC7BIT", "BASIC8BIT", "EXTD7BIT", "EXTD8BIT"}));
        }
    }
    if (m_element->elementClass == 1 && id == MaxVdcExt)
        return MaximumVdcExtent{rectangle(clearPointList(parameters, 2))};
    if (m_element->elementClass == 2 && id == ApplicationDirectoryId)
        return clearApplicationDirectory(parameters);
    if (m_element->elementClass == 1 && id == PictureDirectoryId)
        return clearPictureDirectory(parameters);
    if (m_element->elementClass == 1 && id == SymbolLibraryListId)
        return clearSymbolLibraries(parameters);
    if (m_element->elementClass == 5 && id >= SymbolLibIndex && id <= SymbolOrientationId)
        return clearSymbolAttribute(id, parameters);
    if (m_element->elementClass == 9 && id == ApplicationAttributeId)
        return clearApplicationAttribute(parameters);
    if (m_element->elementClass == 1 && id == FontPropertiesId)
        return clearFontProperties(parameters);
    if (m_element->elementClass == 1 && id == GlyphMappingId)
        return clearGlyphMapping(parameters);
    if (m_element->elementClass == 1 && id == ColorCalibrationId)
        return clearColorCalibration(parameters);
    if (m_element->elementClass == 1 && isColorDescriptor(id))
        return clearColorDescriptor(id, parameters);
    if (m_element->elementClass == 2 && id == ColSelMode)
        return clearColorMode(parameters);
    if (m_element->elementClass == 2 && id == BackCol)
        return clearBackgroundColor(parameters);
    if (m_element->elementClass == 2)
    {
        if (const std::optional<SizeAttribute> attribute = bundleSizeAttribute(id))
            return clearBundle(*attribute, parameters);
        if (id == TRep || id == FRep)
            return clearTextOrFillBundle(id, parameters);
    }
    if (m_element->elementClass == 2 && id == HatchStyleDef)
        return clearHatchDefinition(parameters);
    if (m_element->elementClass == 2 && id == GeoPatternDef)
        return clearGeometricPattern(parameters);
    if (m_element->elementClass == 2 && id == LineEdgeTypeDef)
        return clearLineDefinition(parameters);
    if (m_element->elementClass == 2 && id == DevVP)
        return clearViewport(parameters);
    if (m_element->elementClass == 2 && id == DevVPMode)
        return clearViewportMode(parameters);
    if (m_element->elementClass == 2 && id == DevVPMap)
        return clearViewportMapping(parameters);
    if (m_element->elementClass == 2 && id == ScalMode)
        return clearScaling(parameters);
    if (m_element->elementClass == 2 && isSizeSpecificationModeElement(id))
        return clearSizeMode(id, parameters);
    if (m_element->elementClass == 5)
    {
        if (const std::optional<BundleKind> kind = bundleKind(id))
            return BundleIndex{*kind, attributeIndex(clearSingleInteger(parameters), true)};
        if (const std::optional<TypeAttributeKind> kind = typeAttributeKind(id))
            return TypeAttribute{*kind, attributeIndex(clearSingleInteger(parameters), false)};
        if (id == EdVis)
            return EdgeVisibility{clearEnumeration(clearSingleOperand(parameters), {"OFF", "ON"}) != 0};
        if (id == InterpInterior)
            return clearInterpolation(parameters);
        if (id == IntStyle)
        {
            const int style = clearEnumeration(clearSingleOperand(parameters), {"HOLLOW", "SOLID", "PAT", "HATCH", "EMPTY", "GEOPAT", "INTERP"});
            if (style > maximumInteriorStyle(m_metafileVersion))
                fail(ReadErrorKind::Malformed, "Interior style requires metafile version three");
            return static_cast<InteriorStyle>(style);
        }
        if (id == HatchIndex)
            return HatchIndexAttribute{attributeIndex(clearSingleInteger(parameters), false)};
        if (id == PatIndex)
            return PatternIndexAttribute{attributeIndex(clearSingleInteger(parameters), true)};
        if (id == TPrec)
            return static_cast<TextPrecision>(clearEnumeration(clearSingleOperand(parameters), {"STRING", "CHAR", "STROKE"}));
        if (id == TPath)
            return static_cast<TextPath>(clearEnumeration(clearSingleOperand(parameters), {"RIGHT", "LEFT", "UP", "DOWN"}));
        if (id == TextScore)
            return clearTextScore(parameters);
        if (id == RestrictedTextTypeId)
            return RestrictedTextType{attributeIndex(clearSingleInteger(parameters), true)};
        if (isAdvancedStrokeAttribute(id))
            return clearStroke(id, parameters);
        if (id == CExpFac || id == CSpace)
            return textRealAttribute(id, clearGeneralReal(clearSingleOperand(parameters)));
        if (id == TAlign)
            return clearTextAlignment(parameters);
        if (id == TFIndex)
            return TextFontIndex{attributeIndex(clearSingleInteger(parameters), true)};
        if (id == CSetIndex || id == AltCSetIndex)
            return CharacterSetIndex{attributeIndex(clearSingleInteger(parameters), true), id == AltCSetIndex};
        if (id == AspsFlags)
            return clearAspectSourceFlags(parameters);
        if (id == CHeight)
            return clearCharacterHeight(parameters);
        if (id == PickId)
            return pickIdentifier(clearName(clearSingleOperand(parameters)));
        if (id == COrient)
            return clearCharacterOrientation(parameters);
        if (const std::optional<SizeAttribute> attribute = sizeAttribute(id))
            return clearSize(*attribute, parameters);
        if (const std::optional<ColorAttributeKind> kind = colorAttributeKind(id))
            return clearColorAttribute(*kind, parameters);
        if (id == ColTab)
            return clearColorTable(parameters);
        if (id == FillRef)
            return FillReferencePoint{clearAttributePoints<1>(parameters, true)[0]};
        if (id == PatSize)
        {
            const SpecificationMode mode = m_picture.sizeModes[static_cast<std::size_t>(SizeAttribute::Interior)];
            if (mode != SpecificationMode::Absolute)
            {
                std::size_t position = 0;
                const auto real = [this](const ClearToken &token) -> RealVdcCoordinate { return clearGeneralReal(token); };
                const RealVdcPoint height = clearPoint<RealVdcCoordinate>(parameters, position, real, false);
                const RealVdcPoint width = clearPoint<RealVdcCoordinate>(parameters, position, real, false);
                if (position != parameters.size())
                    fail(ReadErrorKind::Malformed, "Unexpected pattern vector operands");
                return PatternSize{height, width, mode};
            }
            const std::array<VdcPoint, 2> vectors = clearAttributePoints<2>(parameters, false);
            return PatternSize{vectors[0], vectors[1]};
        }
        if (id == PatTab)
            return clearPatternTable(parameters);
    }
    if (m_element->elementClass == 2 && id == vdcExtent)
        return pictureExtent(rectangle(clearPointList(parameters, 2)));
    if (m_element->elementClass == 3)
    {
        if (id == ClipRect)
            return pictureClipRectangle(rectangle(clearPointList(parameters, 2)));
        if (id == SavePrimCtx || id == RestorePrimCtx)
            return primitiveContext(id, clearName(clearSingleOperand(parameters)));
        if (id == MitreLimitId)
            return strokeReal(id, clearGeneralReal(clearSingleOperand(parameters)));
        if (id == GenTextMode)
            return GeneralizedTextPath{static_cast<GeneralizedTextPathMode>(clearEnumeration(
                clearSingleOperand(parameters), {"OFF", "NONAXIS", "AXIS"}))};
        if (id == ProtRegion)
        {
            std::size_t position = 0;
            const std::int64_t index = clearInteger(clearOperand(parameters, position, false));
            clearPointSeparator(parameters, position);
            const std::int64_t mode = clearInteger(clearOperand(parameters, position, false));
            if (position != parameters.size())
                fail(ReadErrorKind::Malformed, "Unexpected protection region operands");
            return protectionRegion(index, mode);
        }
        if (id == AuxCol || id == Transp || id == TranspCellColor)
            return clearTransparencyControl(id, parameters);
        if (id == ClipIndic)
            return clearClipIndicator(parameters);
        if (id >= LineClipMode && id <= EdgeClipMode)
            return setClippingMode(id, static_cast<ClippingMode>(clearEnumeration(clearSingleOperand(parameters),
                {"LOCUS", "SHAPE", "LOCUSTHENSHAPE"})));
        if (id == vdcIntPrec)
        {
            m_picture.integerRange = clearIntegerRange(parameters);
            return VdcIntegerPrecision{m_picture.integerRange};
        }
        if (id == vdcRPrec)
        {
            m_picture.clearRealPrecision = clearRealPrecision(parameters);
            return VdcRealPrecision{m_picture.clearRealPrecision};
        }
    }
    if (m_element->elementClass == 4 && id == Cell_Array)
        return clearCellArray(parameters);
    if ((m_element->elementClass == 6 && id == C_Escape)
        || (m_element->elementClass == 7 && (id == Message || id == Ap_Data)))
        return clearExternal(m_element->elementClass, id, parameters);
    if (m_element->elementClass == 4 && id == Gen_D_Prim)
        return clearGdp(parameters);
    if ((m_element->elementClass == 0 && (id == B_Figure || id == E_Figure))
        || (m_element->elementClass == 3 && id == ::NewRegion)
        || (m_element->elementClass == 4 && id == ::ConnectingEdge))
        return figureElement(!parameters.empty());
    if (m_element->elementClass == 0 && id >= B_CompoundLine && id <= E_CompoundTextPath)
        return compoundElement(!parameters.empty());
    if (m_element->elementClass == 8 && id >= CopySeg && id <= ClipInh)
        return clearSegmentControl(id, parameters);
    if (m_element->elementClass == 8 && id >= SegTran && id <= SegPickPri)
        return clearSegmentAttribute(id, parameters);
    if (m_element->elementClass == 4 && id == Text)
        return clearText(parameters);
    if (m_element->elementClass == 4 && id == Rex_Text)
        return clearRestrictedText(parameters);
    if (m_element->elementClass == 4 && id == App_Text)
        return clearTextPiece(parameters, 0);
    if (m_element->elementClass == 4 && id == C_Rectangle)
        return Rectangle{rectangle(clearPointList(parameters, 2))};
    if (m_element->elementClass == 4 && id == PolySymbolId)
    {
        std::size_t position = 0;
        const std::int64_t index = attributeIndex(clearInteger(clearOperand(parameters, position, false)), true);
        clearPointSeparator(parameters, position);
        return PolySymbol{index, clearPointList(parameters, 1, incremental, position, parameters.size())};
    }
    if (isTileElement(m_element->elementClass, id))
        return clearTile(id, parameters);
    if (m_element->elementClass == 4 && (id == NubId || id == NurbId))
        return clearSpline(id, parameters);
    if (m_element->elementClass == 4 && id == PolyBezierId)
        return clearBezier(parameters);
    if (m_element->elementClass == 4 && isArc(id))
        return clearArc(id, parameters);
    if (m_element->elementClass == 4 && id == Cgm_Circle)
        return clearCircle(parameters);
    if (m_element->elementClass == 4 && id == C_Ellipse)
        return ellipse(clearAttributePoints<3>(parameters, true));
    if (m_element->elementClass == 4 && id == Poly_Set)
        return clearPolygonSet(parameters, incremental);
    if (m_element->elementClass == 4 && (id == PolyLine || id == Dis_Poly || id == PolyMarker || id == C_Polygon))
        return pointPrimitive(id, clearPointList(parameters, minimumPrimitivePoints(id), incremental));
    fail(ReadErrorKind::Unsupported, "Unsupported CGM command");
}

unsigned int StreamReader::binaryWord()
{
    const unsigned int high = octet();
    return (high << 8) | octet();
}

std::string StreamReader::clearString(std::vector<ClearToken> &parameters) const
{
    if (parameters.size() != 1 || parameters.front().kind != ClearKind::String)
        fail(ReadErrorKind::Malformed, "Expected a quoted clear-text string");
    return std::move(parameters.front().text);
}

const ClearToken &StreamReader::clearOperand(const std::vector<ClearToken> &parameters,
    std::size_t &position, bool separator) const
{
    if (separator && position < parameters.size() && parameters[position].kind == ClearKind::Comma)
        ++position;
    if (position == parameters.size() || parameters[position].kind != ClearKind::Word)
        fail(ReadErrorKind::Malformed, "Missing clear-text operand");
    return parameters[position++];
}

std::int64_t StreamReader::clearInteger(const ClearToken &token) const
{
    if (token.kind != ClearKind::Word)
        fail(ReadErrorKind::Malformed, "Expected a clear-text integer");
    try
    {
        return detail::clearInteger(token.text).value();
    }
    catch (const std::invalid_argument &)
    {
        fail(ReadErrorKind::Malformed, "Invalid clear-text integer");
    }
}

const ClearToken &StreamReader::clearSingleOperand(const std::vector<ClearToken> &parameters) const
{
    if (parameters.size() != 1 || parameters.front().kind != ClearKind::Word)
        fail(ReadErrorKind::Malformed, "Expected one clear-text operand");
    return parameters.front();
}

std::int64_t StreamReader::clearSingleInteger(const std::vector<ClearToken> &parameters) const
{
    return clearInteger(clearSingleOperand(parameters));
}

int StreamReader::clearEnumeration(const ClearToken &token, std::initializer_list<std::string_view> names) const
{
    const auto name = std::find(names.begin(), names.end(), token.text);
    if (token.kind != ClearKind::Word || name == names.end())
        fail(ReadErrorKind::Malformed, "Invalid clear-text enumeration");
    return static_cast<int>(name - names.begin());
}

int StreamReader::binaryEnumeration(std::int64_t value, int maximum) const
{
    if (value < 0 || value > maximum)
        fail(ReadErrorKind::Malformed, "Invalid binary enumeration");
    return static_cast<int>(value);
}

std::string StreamReader::clearTrailingString(const std::vector<ClearToken> &parameters, std::size_t position) const
{
    if (position < parameters.size() && parameters[position].kind == ClearKind::Comma)
        ++position;
    std::string value = clearQuotedOperand(parameters, position);
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected operands after the string");
    return value;
}

GeneralizedDrawingPrimitive StreamReader::clearGdp(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const std::int64_t identifier = clearInteger(clearOperand(parameters, position, false));
    if (position == parameters.size() || parameters.back().kind != ClearKind::String)
        fail(ReadErrorKind::Malformed, "Missing generalized primitive data record");
    std::size_t end = parameters.size() - 1;
    if (end > position && parameters[end - 1].kind == ClearKind::Comma)
        --end;
    VdcPointList points = clearPointList(parameters, 0, false, position, end);
    return {identifier, std::move(points), clearTrailingString(parameters, end)};
}

GeneralizedDrawingPrimitive StreamReader::binaryGdp(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const std::int64_t identifier = binaryInteger(data, position, m_integerWidth);
    const std::int64_t count = binaryInteger(data, position, m_integerWidth);
    const std::size_t pairSize = static_cast<std::size_t>(2 * (binaryVdcWidth() / 8));
    const std::size_t remaining = data.size() - position;
    if (count < 0 || remaining == 0 || static_cast<std::uint64_t>(count) > (remaining - 1) / pairSize)
        fail(ReadErrorKind::Malformed, "Invalid generalized primitive point count");
    const std::size_t end = position + static_cast<std::size_t>(count) * pairSize;
    VdcPointList points = binaryPointList(data, 0, position, end);
    position = end;
    std::string record = binaryString(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected data after the generalized primitive record");
    return {identifier, std::move(points), std::move(record)};
}

Element StreamReader::clearExternal(int elementClass, int id, const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const ClearToken &operand = clearOperand(parameters, position, false);
    if (elementClass == 7 && id == Message)
    {
        const MessageAction action = static_cast<MessageAction>(clearEnumeration(operand, {"NOACTION", "ACTION"}));
        return MetafileMessage{action, clearTrailingString(parameters, position)};
    }
    const std::int64_t identifier = clearInteger(operand);
    std::string record = clearTrailingString(parameters, position);
    if (elementClass == 6)
        return EscapeRecord{identifier, std::move(record)};
    return ApplicationData{identifier, std::move(record)};
}

Element StreamReader::binaryExternal(int elementClass, int id, const std::vector<std::uint8_t> &data) const
{
    const bool message = elementClass == 7 && id == Message;
    std::size_t position = 0;
    const std::int64_t operand = binaryInteger(data, position, message ? 16 : m_integerWidth);
    std::string record = binaryString(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected data after the external record");
    if (message)
        return MetafileMessage{static_cast<MessageAction>(binaryEnumeration(operand, 1)), std::move(record)};
    if (elementClass == 6)
        return EscapeRecord{operand, std::move(record)};
    return ApplicationData{operand, std::move(record)};
}

std::string StreamReader::clearQuotedOperand(const std::vector<ClearToken> &parameters,
    std::size_t &position) const
{
    if (position == parameters.size() || parameters[position].kind != ClearKind::String)
        fail(ReadErrorKind::Malformed, "Expected a quoted string operand");
    return parameters[position++].text;
}

FontListDescriptor StreamReader::clearFontList(const std::vector<ClearToken> &parameters)
{
    std::size_t position = 0;
    FontListDescriptor list{{clearQuotedOperand(parameters, position)}};
    while (position < parameters.size())
    {
        clearPointSeparator(parameters, position);
        list.names.push_back(clearQuotedOperand(parameters, position));
    }
    m_fontCount = list.names.size();
    return list;
}

FontListDescriptor StreamReader::binaryFontList(const std::vector<std::uint8_t> &data)
{
    std::size_t position = 0;
    FontListDescriptor list{};
    while (position < data.size())
        list.names.push_back(binaryString(data, position));
    m_fontCount = list.names.size();
    return list;
}

CharacterSetList StreamReader::clearCharacterSetList(const std::vector<ClearToken> &parameters)
{
    if (parameters.empty())
        fail(ReadErrorKind::Malformed, "Expected a character set declaration");
    std::size_t position = 0;
    CharacterSetList list{};
    while (position < parameters.size())
    {
        clearPointSeparator(parameters, position);
        const CharacterSetType type = static_cast<CharacterSetType>(clearEnumeration(
            clearOperand(parameters, position, false),
            {"STD94", "STD96", "STD94MULTIBYTE", "STD96MULTIBYTE", "COMPLETECODE"}));
        if (position < parameters.size() && parameters[position].kind == ClearKind::Comma)
            ++position;
        std::string designation = clearQuotedOperand(parameters, position);
        if (designation.empty())
            fail(ReadErrorKind::Malformed, "Expected a character set designation");
        list.sets.push_back({type, std::move(designation)});
    }

    if (!m_glyphIndices.empty() && static_cast<std::uint64_t>(*m_glyphIndices.begin()) <= list.sets.size())
        fail(ReadErrorKind::Malformed, "Character set list overlaps a glyph mapping");
    m_characterSetCount = list.sets.size();
    return list;
}

CharacterSetList StreamReader::binaryCharacterSetList(const std::vector<std::uint8_t> &data)
{
    if (data.empty())
        fail(ReadErrorKind::Malformed, "Expected a character set declaration");
    std::size_t position = 0;
    CharacterSetList list{};
    while (position < data.size())
    {
        const CharacterSetType type = static_cast<CharacterSetType>(binaryEnumeration(binaryInteger(data, position, 16), 4));
        std::string designation = binaryString(data, position);
        if (designation.empty())
            fail(ReadErrorKind::Malformed, "Expected a character set designation");
        list.sets.push_back({type, std::move(designation)});
    }

    if (!m_glyphIndices.empty() && static_cast<std::uint64_t>(*m_glyphIndices.begin()) <= list.sets.size())
        fail(ReadErrorKind::Malformed, "Character set list overlaps a glyph mapping");
    m_characterSetCount = list.sets.size();
    return list;
}

AspectSourceFlags StreamReader::clearAspectSourceFlags(const std::vector<ClearToken> &parameters) const
{
    struct Group
    {
        std::string_view name;
        Aspect first;
        int count;
    };
    constexpr Group groups[] = {
        {"ALL", Aspect::LineType, 18}, {"ALLLINE", Aspect::LineType, 3},
        {"ALLMARKER", Aspect::MarkerType, 3}, {"ALLTEXT", Aspect::TextFontIndex, 5},
        {"ALLFILL", Aspect::InteriorStyle, 4}, {"ALLEDGE", Aspect::EdgeType, 3}};
    if (parameters.empty())
        fail(ReadErrorKind::Malformed, "Expected an aspect source flag");
    AspectSourceFlags values{};
    std::size_t position = 0;
    while (position < parameters.size())
    {
        clearPointSeparator(parameters, position);
        const std::string &name = clearOperand(parameters, position, false).text;
        clearPointSeparator(parameters, position);
        const AspectSource source = static_cast<AspectSource>(
            clearEnumeration(clearOperand(parameters, position, false), {"INDIV", "BUNDLED"}));
        const auto group = std::find_if(std::begin(groups), std::end(groups),
            [&name](const Group &entry) { return entry.name == name; });
        if (group != std::end(groups))
        {
            const int first = static_cast<int>(group->first);
            for (int offset = 0; offset < group->count; ++offset)
                values.flags.push_back({static_cast<Aspect>(first + offset), source});
            continue;
        }
        const std::optional<ElementId> id = clearTextElementId(name);
        if (!id || id->elementClass != 5)
            fail(ReadErrorKind::Malformed, "Invalid aspect source flag name");
        const int *aspect = std::find(std::begin(aspectAttributeIds), std::end(aspectAttributeIds), id->elementId);
        if (aspect == std::end(aspectAttributeIds))
            fail(ReadErrorKind::Malformed, "Invalid aspect source flag name");
        values.flags.push_back({static_cast<Aspect>(aspect - std::begin(aspectAttributeIds)), source});
    }
    return values;
}

AspectSourceFlags StreamReader::binaryAspectSourceFlags(const std::vector<std::uint8_t> &data) const
{
    constexpr std::size_t pairSize = 4;
    if (data.empty() || data.size() % pairSize != 0 || data.size() / pairSize > std::size(aspectAttributeIds))
        fail(ReadErrorKind::Malformed, "Invalid number of binary aspect source flag operands");
    AspectSourceFlags values{};
    std::size_t position = 0;
    while (position < data.size())
    {
        const int aspect = binaryEnumeration(binaryInteger(data, position, 16),
            static_cast<int>(std::size(aspectAttributeIds)) - 1);
        const int source = binaryEnumeration(binaryInteger(data, position, 16), 1);
        values.flags.push_back({static_cast<Aspect>(aspect), static_cast<AspectSource>(source)});
    }
    return values;
}

std::int64_t StreamReader::attributeIndex(std::int64_t value, bool positive) const
{
    if (value == 0 || (positive && value < 0))
        fail(ReadErrorKind::Malformed, "Invalid attribute index");
    return value;
}

ClearTextIntegerRange StreamReader::clearIntegerRange(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const std::int64_t minimum = clearInteger(clearOperand(parameters, position, false));
    const std::int64_t maximum = clearInteger(clearOperand(parameters, position, true));
    if (position != parameters.size() || minimum > maximum)
        fail(ReadErrorKind::Malformed, "Invalid clear-text integer range");
    return {minimum, maximum};
}

double StreamReader::clearReal(const ClearToken &token) const
{
    try
    {
        return detail::clearReal(token.text);
    }
    catch (const std::invalid_argument &)
    {
        fail(ReadErrorKind::Malformed, "Invalid clear-text real");
    }
}

ClearTextRealPrecision StreamReader::clearRealPrecision(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const double minimum = clearReal(clearOperand(parameters, position, false));
    const double maximum = clearReal(clearOperand(parameters, position, true));
    const std::int64_t digits = clearInteger(clearOperand(parameters, position, true));
    if (position != parameters.size() || minimum > maximum || digits < 1)
        fail(ReadErrorKind::Malformed, "Invalid clear-text real precision");
    return {minimum, maximum, digits};
}

VdcType StreamReader::clearVdcType(const std::vector<ClearToken> &parameters)
{
    if (parameters.size() != 1 || parameters.front().kind != ClearKind::Word)
        fail(ReadErrorKind::Malformed, "Expected one clear-text VDC type");
    if (parameters.front().text == "INTEGER")
        m_vdcType = VdcType::Integer;
    else if (parameters.front().text == "REAL")
        m_vdcType = VdcType::Real;
    else
        fail(ReadErrorKind::Malformed, "Invalid clear-text VDC type");
    return m_vdcType;
}

std::int64_t StreamReader::clearVdcCoordinate(const ClearToken &token) const
{
    const std::int64_t value = clearInteger(token);
    if (value < m_picture.integerRange.minimum || value > m_picture.integerRange.maximum)
        fail(ReadErrorKind::Malformed, "VDC coordinate is outside the declared range");
    return value;
}

RealVdcCoordinate StreamReader::clearRealVdcCoordinate(const ClearToken &token) const
{
    const double value = clearReal(token);
    if (value < m_picture.clearRealPrecision.minimum || value > m_picture.clearRealPrecision.maximum)
        fail(ReadErrorKind::Malformed, "VDC coordinate is outside the declared range");
    return value;
}

std::int64_t StreamReader::addDelta(std::int64_t value, std::int64_t delta) const
{
    if ((delta > 0 && value > std::numeric_limits<std::int64_t>::max() - delta)
        || (delta < 0 && value < std::numeric_limits<std::int64_t>::min() - delta))
        fail(ReadErrorKind::Malformed, "Incremental VDC integer overflow");
    return value + delta;
}

RealVdcCoordinate StreamReader::addDelta(const RealVdcCoordinate &value, const RealVdcCoordinate &delta) const
{
    const double result = std::get<double>(value) + std::get<double>(delta);
    if (!std::isfinite(result))
        fail(ReadErrorKind::Malformed, "Nonfinite incremental VDC position");
    return result;
}

template<typename Coordinate>
Point<Coordinate> StreamReader::applyDelta(const Point<Coordinate> &point, const Point<Coordinate> &delta) const
{
    return {addDelta(point.x, delta.x), addDelta(point.y, delta.y)};
}

template<typename Coordinate, typename ReadCoordinate>
std::vector<Point<Coordinate>> StreamReader::clearPoints(const std::vector<ClearToken> &parameters,
    ReadCoordinate readCoordinate, bool incremental, std::size_t start, std::size_t end) const
{
    std::vector<Point<Coordinate>> points;
    std::size_t position = start;
    while (position < end)
    {
        Point<Coordinate> point = clearPoint<Coordinate>(parameters, position, readCoordinate);
        if (incremental && !points.empty())
            point = applyDelta(points.back(), point);
        points.push_back(point);
    }
    if (position != end)
        fail(ReadErrorKind::Malformed, "Incomplete clear-text point before the record");
    return points;
}

void StreamReader::clearPointSeparator(const std::vector<ClearToken> &parameters, std::size_t &position) const
{
    const bool comma = position != 0 && position < parameters.size() && parameters[position].kind == ClearKind::Comma;
    if (comma)
        ++position;
    if (position == parameters.size() || (!comma && !parameters[position].softSeparator))
        fail(ReadErrorKind::Malformed, "Missing clear-text separator");
}

template<typename Coordinate, typename ReadCoordinate>
Point<Coordinate> StreamReader::clearPoint(const std::vector<ClearToken> &parameters, std::size_t &position,
    ReadCoordinate readCoordinate, bool allowGrouped) const
{
    clearPointSeparator(parameters, position);
    const bool parenthesized = parameters[position].kind == ClearKind::LeftParen;
    if (parenthesized && !allowGrouped)
        fail(ReadErrorKind::Malformed, "Unexpected parenthesis in VDC vector");
    if (parenthesized)
        ++position;
    const Coordinate x = readCoordinate(clearOperand(parameters, position, false));
    const Coordinate y = readCoordinate(clearOperand(parameters, position, true));
    if (parenthesized)
    {
        if (position == parameters.size() || parameters[position].kind != ClearKind::RightParen)
            fail(ReadErrorKind::Malformed, "Expected closing parenthesis after VDC point");
        ++position;
    }
    return {x, y};
}

VdcPoint StreamReader::clearVdcPoint(const std::vector<ClearToken> &parameters, std::size_t &position,
    bool allowGrouped) const
{
    if (m_vdcType == VdcType::Real)
    {
        return clearPoint<RealVdcCoordinate>(parameters, position,
            [this](const ClearToken &token) { return clearRealVdcCoordinate(token); }, allowGrouped);
    }
    return clearPoint<std::int64_t>(parameters, position,
        [this](const ClearToken &token) { return clearVdcCoordinate(token); }, allowGrouped);
}

VdcPoint StreamReader::binaryVdcPoint(const std::vector<std::uint8_t> &data, std::size_t &position) const
{
    if (m_vdcType == VdcType::Real)
        return RealVdcPoint{binaryRealVdcCoordinate(data, position), binaryRealVdcCoordinate(data, position)};
    return Point<std::int64_t>{binaryInteger(data, position, m_picture.integerWidth),
        binaryInteger(data, position, m_picture.integerWidth)};
}

template<std::size_t count>
std::array<VdcPoint, count> StreamReader::clearAttributePoints(const std::vector<ClearToken> &parameters,
    bool allowGrouped) const
{
    std::size_t position = 0;
    std::array<VdcPoint, count> points;
    for (VdcPoint &point : points)
        point = clearVdcPoint(parameters, position, allowGrouped);
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected VDC attribute operands");
    return points;
}

template<std::size_t count>
std::array<VdcPoint, count> StreamReader::binaryAttributePoints(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    std::array<VdcPoint, count> points;
    for (VdcPoint &point : points)
        point = binaryVdcPoint(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected VDC attribute operands");
    return points;
}

CharacterOrientation StreamReader::clearCharacterOrientation(const std::vector<ClearToken> &parameters) const
{
    const std::array<VdcPoint, 2> points = clearAttributePoints<2>(parameters, false);
    return {points[0], points[1]};
}

CharacterOrientation StreamReader::binaryCharacterOrientation(const std::vector<std::uint8_t> &data) const
{
    const std::array<VdcPoint, 2> points = binaryAttributePoints<2>(data);
    return {points[0], points[1]};
}

TextElement StreamReader::clearText(const std::vector<ClearToken> &parameters)
{
    std::size_t position = 0;
    const VdcPoint point = clearVdcPoint(parameters, position, true);
    clearPointSeparator(parameters, position);
    AppendText piece = clearTextPiece(parameters, position);
    return {point, piece.flag, std::move(piece.text)};
}

RestrictedText StreamReader::clearRestrictedText(const std::vector<ClearToken> &parameters)
{
    std::size_t position = 0;
    const NumericOperand width = clearVdcOperand(clearOperand(parameters, position, false));
    clearPointSeparator(parameters, position);
    const NumericOperand height = clearVdcOperand(clearOperand(parameters, position, false));
    validateTextExtents(width, height);
    const VdcPoint point = clearVdcPoint(parameters, position, true);
    clearPointSeparator(parameters, position);
    AppendText piece = clearTextPiece(parameters, position);
    return {width, height, point, piece.flag, std::move(piece.text)};
}

AppendText StreamReader::clearTextPiece(const std::vector<ClearToken> &parameters, std::size_t position)
{
    const TextFlag flag = static_cast<TextFlag>(clearEnumeration(
        clearOperand(parameters, position, false), {"NOTFINAL", "FINAL"}));
    std::string text = clearTrailingString(parameters, position);
    if (flag == TextFlag::Final && !m_applications.finalAppendAllowed())
        fail(ReadErrorKind::Malformed, "An application structure substring must leave text open");
    m_textOpen = flag == TextFlag::NotFinal;
    return {flag, std::move(text)};
}

VdcPointList StreamReader::clearPointList(const std::vector<ClearToken> &parameters,
    std::size_t minimum, bool incremental) const
{
    return clearPointList(parameters, minimum, incremental, 0, parameters.size());
}

VdcPointList StreamReader::clearPointList(const std::vector<ClearToken> &parameters,
    std::size_t minimum, bool incremental, std::size_t start, std::size_t end) const
{
    VdcPointList points;
    if (m_vdcType == VdcType::Real)
    {
        points = clearPoints<RealVdcCoordinate>(parameters,
            [this](const ClearToken &token) { return clearRealVdcCoordinate(token); }, incremental, start, end);
    }
    else
    {
        points = clearPoints<std::int64_t>(parameters,
            [this](const ClearToken &token) { return clearVdcCoordinate(token); }, incremental, start, end);
    }
    if (std::visit([](const auto &values) { return values.size(); }, points) < minimum)
        fail(ReadErrorKind::Malformed, "Too few points in clear-text point list");
    return points;
}

std::size_t StreamReader::minimumPrimitivePoints(int id)
{
    return id == PolyMarker ? 1 : (id == PolyLine || id == Dis_Poly) ? 2 : 3;
}

Element StreamReader::pointPrimitive(int id, VdcPointList points) const
{
    if (id == Dis_Poly)
    {
        if (std::visit([](const auto &values) { return values.size() % 2 != 0; }, points))
            fail(ReadErrorKind::Malformed, "Disjoint polyline requires complete endpoint pairs");
        return DisjointPolyline{std::move(points)};
    }
    if (id == PolyMarker)
        return Polymarker{std::move(points)};
    if (id == C_Polygon)
        return Polygon{std::move(points)};
    if (m_vdcType == VdcType::Real)
        return RealPolyline{std::get<std::vector<RealVdcPoint>>(std::move(points))};
    return IntegerPolyline{std::get<std::vector<Point<std::int64_t>>>(std::move(points))};
}

PolygonSet StreamReader::clearPolygonSet(const std::vector<ClearToken> &parameters, bool incremental) const
{
    std::size_t position = 0;
    std::vector<FlaggedVdcPoint> vertices;
    while (position < parameters.size())
    {
        VdcPoint point = clearVdcPoint(parameters, position, true);
        if (incremental && !vertices.empty())
        {
            point = std::visit([this, &point](const auto &previous) -> VdcPoint {
                using PointType = std::decay_t<decltype(previous)>;
                return applyDelta(previous, std::get<PointType>(point));
            }, vertices.back().point);
        }
        clearPointSeparator(parameters, position);
        const PolygonEdge edge = static_cast<PolygonEdge>(clearEnumeration(
            clearOperand(parameters, position, false), {"INVIS", "VIS", "CLOSEINVIS", "CLOSEVIS"}));
        vertices.push_back({point, edge});
    }
    return polygonSet(std::move(vertices));
}

PolygonSet StreamReader::binaryPolygonSet(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    std::vector<FlaggedVdcPoint> vertices;
    while (position < data.size())
    {
        const VdcPoint point = binaryVdcPoint(data, position);
        const PolygonEdge edge = static_cast<PolygonEdge>(binaryEnumeration(binaryInteger(data, position, 16), 3));
        vertices.push_back({point, edge});
    }
    return polygonSet(std::move(vertices));
}

PolygonSet StreamReader::polygonSet(std::vector<FlaggedVdcPoint> vertices) const
{
    if (vertices.size() < 3)
        fail(ReadErrorKind::Malformed, "A polygon set requires at least three vertices");
    return {std::move(vertices)};
}

VdcRectangle StreamReader::rectangle(VdcPointList points) const
{
    return std::visit([this](auto &values) -> VdcRectangle {
        if (values.size() != 2)
            fail(ReadErrorKind::Malformed, "A VDC rectangle requires exactly two corners");
        using PointType = typename std::decay_t<decltype(values)>::value_type;
        return std::array<PointType, 2>{std::move(values[0]), std::move(values[1])};
    }, points);
}

VdcExtent StreamReader::pictureExtent(VdcRectangle corners)
{
    if (m_inDefaults)
        m_picture.extent = corners;
    return {std::move(corners)};
}

ClipRectangle StreamReader::pictureClipRectangle(VdcRectangle corners)
{
    m_picture.clipRectangle = corners;
    return {std::move(corners)};
}

VdcRectangle StreamReader::defaultClipRectangle() const
{
    if (m_picture.clipRectangle)
        return *m_picture.clipRectangle;
    if (m_defaultPicture.extent)
        return *m_defaultPicture.extent;
    if (m_vdcType == VdcType::Integer)
        return IntegerVdcRectangle{{{0, 0}, {32767, 32767}}};
    if (m_encoding == Encoding::Binary)
    {
        const FixedPointReal zero{0, 0};
        const FixedPointReal one{1, 0};
        return RealVdcRectangle{{{zero, zero}, {one, one}}};
    }
    return RealVdcRectangle{{{0.0, 0.0}, {1.0, 1.0}}};
}

SizeSpecification StreamReader::setSizeMode(int id, SpecificationMode mode)
{
    if (!supportsSizeSpecificationMode(mode, m_metafileVersion))
        fail(ReadErrorKind::Malformed, "Size specification mode is invalid for this metafile version");
    const SizeAttribute attribute = id == InteriorModeId ? SizeAttribute::Interior : static_cast<SizeAttribute>(id - LWidSpecMode);
    m_picture.sizeModes[static_cast<std::size_t>(attribute)] = mode;
    return {attribute, mode};
}

SizeSpecification StreamReader::clearSizeMode(int id, const std::vector<ClearToken> &parameters)
{
    if (parameters.size() != 1 || parameters.front().kind != ClearKind::Word)
        fail(ReadErrorKind::Malformed, "Expected one size specification mode");
    static const std::string_view names[] = {"ABS", "SCALED", "FRACTIONAL", "MM"};
    for (std::size_t i = 0; i < std::size(names); ++i)
    {
        if (parameters.front().text == names[i])
            return setSizeMode(id, static_cast<SpecificationMode>(i));
    }
    fail(ReadErrorKind::Malformed, "Invalid clear-text size specification mode");
}

NumericOperand StreamReader::clearSizeOperand(SizeAttribute attribute, const ClearToken &token) const
{
    if (m_picture.sizeModes[static_cast<std::size_t>(attribute)] == SpecificationMode::Absolute)
        return clearVdcOperand(token);
    return clearGeneralReal(token);
}

NumericOperand StreamReader::binarySizeOperand(SizeAttribute attribute, const std::vector<std::uint8_t> &data,
    std::size_t &position) const
{
    if (m_picture.sizeModes[static_cast<std::size_t>(attribute)] == SpecificationMode::Absolute)
        return binaryVdcOperand(data, position);
    const RealOperand value = binaryReal(data, position, m_generalRealPrecision);
    return std::visit([](auto operand) -> NumericOperand { return operand; }, value);
}

AttributeSize StreamReader::clearSize(SizeAttribute attribute, const std::vector<ClearToken> &parameters) const
{
    return size(attribute, clearSizeOperand(attribute, clearSingleOperand(parameters)));
}

AttributeSize StreamReader::binarySize(SizeAttribute attribute, const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const NumericOperand operand = binarySizeOperand(attribute, data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected binary size operands");
    return size(attribute, operand);
}

template<typename... Operands>
bool isNegative(const std::variant<Operands...> &value)
{
    return std::visit([](auto operand) {
        if constexpr (std::is_same_v<decltype(operand), FixedPointReal>)
            return operand.whole < 0;
        else
            return operand < 0;
    }, value);
}

double StreamReader::clearGeneralReal(const ClearToken &token) const
{
    const double value = clearReal(token);
    if (value < m_generalClearRealPrecision.minimum || value > m_generalClearRealPrecision.maximum)
        fail(ReadErrorKind::Malformed, "Operand is outside the declared general real range");
    return value;
}

RealOperand StreamReader::binaryGeneralReal(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const RealOperand value = binaryReal(data, position, m_generalRealPrecision);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected binary real operands");
    return value;
}

std::size_t StreamReader::interpolationStages(InterpolationStyle style, std::int64_t count, std::size_t remaining) const
{
    if (count < 0 || static_cast<std::uint64_t>(count) > remaining
        || (style == InterpolationStyle::Triangular ? count != 0 : count == 0))
        fail(ReadErrorKind::Malformed, "Invalid interpolation stage count");
    return static_cast<std::size_t>(count);
}

void StreamReader::validateInterpolation(const InterpolatedInterior &interior) const
{
    if (!validInterpolationGeometry(interior.geometry) || !validInterpolationStages(interior.style, interior.stages))
        fail(ReadErrorKind::Malformed, "Invalid interpolation geometry or stages");
}

InterpolatedInterior StreamReader::clearInterpolation(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const auto operand = [&] () -> const ClearToken & {
        clearPointSeparator(parameters, position);
        return clearOperand(parameters, position, false);
    };
    const InterpolationStyle style = static_cast<InterpolationStyle>(clearInteger(operand()));
    const std::size_t geometrySize = interpolationGeometrySize(style);
    if (geometrySize == 0)
        fail(ReadErrorKind::Malformed, "Invalid interpolation style");
    InterpolatedInterior result{style, m_picture.sizeModes[3], {}, {}, {}};
    for (std::size_t i = 0; i < geometrySize; ++i)
        result.geometry.push_back(clearSizeOperand(SizeAttribute::Interior, operand()));
    const std::int64_t stageCount = clearInteger(operand());
    const std::size_t stages = interpolationStages(style, stageCount, parameters.size() - position);
    for (std::size_t i = 0; i < stages; ++i)
        result.stages.emplace_back(clearGeneralReal(operand()));
    const std::size_t colors = interpolationColorCount(style, stages);
    for (std::size_t i = 0; i < colors; ++i)
    {
        clearPointSeparator(parameters, position);
        result.colors.push_back(clearColorOperand(parameters, position, clearPictureColorLimit()));
    }
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected interpolation operands");
    validateInterpolation(result);
    return result;
}

InterpolatedInterior StreamReader::binaryInterpolation(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const InterpolationStyle style = static_cast<InterpolationStyle>(binaryInteger(data, position, m_indexWidth));
    const std::size_t geometrySize = interpolationGeometrySize(style);
    if (geometrySize == 0)
        fail(ReadErrorKind::Malformed, "Invalid interpolation style");
    InterpolatedInterior result{style, m_picture.sizeModes[3], {}, {}, {}};
    for (std::size_t i = 0; i < geometrySize; ++i)
        result.geometry.push_back(binarySizeOperand(SizeAttribute::Interior, data, position));
    const std::int64_t stageCount = binaryInteger(data, position, m_integerWidth);
    const std::size_t stages = interpolationStages(style, stageCount, data.size() - position);
    for (std::size_t i = 0; i < stages; ++i)
        result.stages.push_back(binaryReal(data, position, m_generalRealPrecision));
    const std::size_t colors = interpolationColorCount(style, stages);
    for (std::size_t i = 0; i < colors; ++i)
        result.colors.push_back(binaryColorOperand(data, position));
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected interpolation operands");
    validateInterpolation(result);
    return result;
}

int StreamReader::textScoreIndex(std::int64_t type) const
{
    if (type <= 0 || type > std::numeric_limits<int>::max())
        fail(ReadErrorKind::Malformed, "Invalid text score index");
    return static_cast<int>(type);
}

TextScoreType StreamReader::clearTextScore(const std::vector<ClearToken> &parameters) const
{
    TextScoreType result;
    std::size_t position = 0;
    do
    {
        clearPointSeparator(parameters, position);
        const int type = textScoreIndex(clearInteger(clearOperand(parameters, position, false)));
        clearPointSeparator(parameters, position);
        const bool enabled = clearEnumeration(clearOperand(parameters, position, false), {"OFF", "ON"}) != 0;
        result.scores.push_back({type, enabled});
    } while (position < parameters.size());
    return result;
}

TextScoreType StreamReader::binaryTextScore(const std::vector<std::uint8_t> &data) const
{
    TextScoreType result;
    std::size_t position = 0;
    do
    {
        const int type = textScoreIndex(binaryInteger(data, position, m_indexWidth));
        const bool enabled = binaryEnumeration(binaryInteger(data, position, 16), 1) != 0;
        result.scores.push_back({type, enabled});
    } while (position < data.size());
    return result;
}

Element StreamReader::strokeIndexes(int id, std::int64_t first, std::int64_t second) const
{
    const StrokeTarget target = id >= ECap ? StrokeTarget::Edge : StrokeTarget::Line;
    if (id == LCap || id == ECap)
        return StrokeCap{target, attributeIndex(first, true), attributeIndex(second, true)};
    if (id == LJoin || id == EJoin)
        return StrokeJoin{target, attributeIndex(first, true)};
    return StrokeContinuation{target, attributeIndex(first, true)};
}

Element StreamReader::strokeReal(int id, RealOperand value) const
{
    if (!validStrokeReal(id, value))
        fail(ReadErrorKind::Malformed, "Stroke real operand is out of range");
    if (id == MitreLimitId)
        return MitreLimit{value};
    return StrokeInitialOffset{id == ETypeOffset ? StrokeTarget::Edge : StrokeTarget::Line, value};
}

Element StreamReader::clearStroke(int id, const std::vector<ClearToken> &parameters) const
{
    if (id == LTypeOffset || id == ETypeOffset)
        return strokeReal(id, clearGeneralReal(clearSingleOperand(parameters)));
    if (id != LCap && id != ECap)
        return strokeIndexes(id, clearSingleInteger(parameters), 0);
    std::size_t position = 0;
    const std::int64_t cap = clearInteger(clearOperand(parameters, position, false));
    clearPointSeparator(parameters, position);
    const std::int64_t dashCap = clearInteger(clearOperand(parameters, position, false));
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected cap operands");
    return strokeIndexes(id, cap, dashCap);
}

Element StreamReader::binaryStroke(int id, const std::vector<std::uint8_t> &data) const
{
    if (id == LTypeOffset || id == ETypeOffset)
        return strokeReal(id, binaryGeneralReal(data));
    if (id != LCap && id != ECap)
        return strokeIndexes(id, binarySingleInteger(data, m_indexWidth), 0);
    std::size_t position = 0;
    const std::int64_t cap = binaryInteger(data, position, m_indexWidth);
    const std::int64_t dashCap = binaryInteger(data, position, m_indexWidth);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected cap operands");
    return strokeIndexes(id, cap, dashCap);
}

Element StreamReader::textRealAttribute(int id, RealOperand value) const
{
    if (id == CSpace)
        return CharacterSpacing{value};
    if (isNegative(value))
        fail(ReadErrorKind::Malformed, "Character expansion must be nonnegative");
    return CharacterExpansion{value};
}

TextAlignment StreamReader::clearTextAlignment(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const HorizAlign horizontal = static_cast<HorizAlign>(clearEnumeration(
        clearOperand(parameters, position, false), {"NORMHORIZ", "LEFT", "CTR", "RIGHT", "CONTHORIZ"}));
    clearPointSeparator(parameters, position);
    const VertAlign vertical = static_cast<VertAlign>(clearEnumeration(
        clearOperand(parameters, position, false), {"NORMVERT", "TOP", "CAP", "HALF", "BASE", "BOTTOM", "CONTVERT"}));
    clearPointSeparator(parameters, position);
    const double continuousHorizontal = clearGeneralReal(clearOperand(parameters, position, false));
    clearPointSeparator(parameters, position);
    const double continuousVertical = clearGeneralReal(clearOperand(parameters, position, false));
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected text alignment operands");
    return {horizontal, vertical, continuousHorizontal, continuousVertical};
}

TextAlignment StreamReader::binaryTextAlignment(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const HorizAlign horizontal = static_cast<HorizAlign>(binaryEnumeration(binaryInteger(data, position, 16), 4));
    const VertAlign vertical = static_cast<VertAlign>(binaryEnumeration(binaryInteger(data, position, 16), 6));
    const RealOperand continuousHorizontal = binaryReal(data, position, m_generalRealPrecision);
    const RealOperand continuousVertical = binaryReal(data, position, m_generalRealPrecision);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected text alignment operands");
    return {horizontal, vertical, continuousHorizontal, continuousVertical};
}

NumericOperand StreamReader::clearVdcOperand(const ClearToken &token) const
{
    if (m_vdcType == VdcType::Integer)
        return clearVdcCoordinate(token);
    return std::get<double>(clearRealVdcCoordinate(token));
}

NumericOperand StreamReader::binaryVdcOperand(const std::vector<std::uint8_t> &data, std::size_t &position) const
{
    if (m_vdcType == VdcType::Integer)
        return binaryInteger(data, position, m_picture.integerWidth);
    return std::visit([](auto operand) -> NumericOperand { return operand; }, binaryRealVdcCoordinate(data, position));
}

void StreamReader::validateTextExtents(const NumericOperand &width, const NumericOperand &height) const
{
    if (isNegative(width) || isNegative(height))
        fail(ReadErrorKind::Malformed, "Restricted text dimensions must be nonnegative");
}

void StreamReader::validateArcVectors(const VdcPoint &startVector, const VdcPoint &endVector) const
{
    const bool nonzero = std::visit([&endVector](const auto &start) {
        using PointType = std::decay_t<decltype(start)>;
        return nonzeroArcVectors(start, std::get<PointType>(endVector));
    }, startVector);
    if (!nonzero)
        fail(ReadErrorKind::Malformed, "Arc vectors must be nonzero");
}

template<typename ReadPoint, typename ReadRadius, typename ReadClosure>
Element StreamReader::readArc(int id, ReadPoint readPoint, ReadRadius readRadius, ReadClosure readClosure) const
{
    const VdcPoint first = readPoint();
    const VdcPoint second = readPoint();
    const VdcPoint third = readPoint();
    const auto closure = [id, &readClosure]() -> std::optional<ArcClosure> {
        if (id == Circ_3_Close || id == Circ_C_Close || id == El_Arc_Close)
            return readClosure();
        return std::nullopt;
    };
    if (id == Circ_3 || id == Circ_3_Close)
        return CircularArcThreePoint{first, second, third, closure()};
    if (id == Circ_Centre || id == Circ_C_Close || id == Circ_C_Reversed)
    {
        validateArcVectors(second, third);
        const NumericOperand radius = readRadius();
        validateRadius(radius);
        if (id == Circ_C_Reversed)
            return CircularArcCenterReversed{first, second, third, radius};
        return CircularArcCenter{first, second, third, radius, closure()};
    }
    if (id == ParabolicArcId)
    {
        if (!validConicPoints({first, second, third}))
            fail(ReadErrorKind::Malformed, "Invalid parabolic arc points");
        return ParabolicArc{first, second, third};
    }
    if (id == HyperbolicArcId)
    {
        const VdcPoint start = readPoint();
        const VdcPoint end = readPoint();
        if (!validConicPoints({first, second, third, start, end}))
            fail(ReadErrorKind::Malformed, "Invalid hyperbolic arc points or directions");
        return HyperbolicArc{first, second, third, start, end};
    }
    const Ellipse axes = ellipse({first, second, third});
    const VdcPoint startVector = readPoint();
    const VdcPoint endVector = readPoint();
    validateArcVectors(startVector, endVector);
    return EllipticalArc{axes, startVector, endVector, closure()};
}

void StreamReader::validateSplineCounts(std::int64_t order, std::int64_t count, std::size_t remaining,
    std::size_t pointSize, std::size_t realSize, bool rational) const
{
    if (order <= 0 || count < order || count > std::numeric_limits<int>::max())
        fail(ReadErrorKind::Malformed, "Invalid spline order or control-point count");
    const std::uint64_t points = static_cast<std::uint64_t>(count);
    const std::uint64_t reals = points + static_cast<std::uint64_t>(order) + 2 + (rational ? points : 0);
    if (points * pointSize + reals * realSize > remaining)
        fail(ReadErrorKind::Malformed, "Spline counts exceed the remaining operands");
}

template<typename ReadPoint, typename ReadReal>
Element StreamReader::readSpline(int id, int order, int count, ReadPoint point, ReadReal real) const
{
    SplineCurve curve{order, {}, {}, 0.0, 0.0};
    for (int i = 0; i < count; ++i)
        curve.controlPoints.push_back(point());
    const std::size_t knots = static_cast<std::size_t>(count) + static_cast<std::size_t>(order);
    for (std::size_t i = 0; i < knots; ++i)
        curve.knots.push_back(real());
    curve.start = real();
    curve.end = real();
    std::vector<RealOperand> weights;
    if (id == NurbId)
        for (int i = 0; i < count; ++i)
            weights.push_back(real());
    if (!validSpline(curve, id == NurbId, weights))
        fail(ReadErrorKind::Malformed, "Invalid spline knots or parameter interval");
    if (id == NurbId)
        return NonUniformRationalBSpline{std::move(curve), std::move(weights)};
    return NonUniformBSpline{std::move(curve)};
}

Element StreamReader::clearSpline(int id, const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const std::int64_t order = clearInteger(clearOperand(parameters, position, false));
    const std::int64_t count = clearInteger(clearOperand(parameters, position, true));
    validateSplineCounts(order, count, parameters.size() - position, 2, 1, id == NurbId);
    Element value = readSpline(id, static_cast<int>(order), static_cast<int>(count),
        [&] { return clearVdcPoint(parameters, position, true); },
        [&] { return clearGeneralReal(clearOperand(parameters, position, true)); });
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected spline operands");
    return value;
}

Element StreamReader::binarySpline(int id, const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const std::int64_t order = binaryInteger(data, position, m_integerWidth);
    const std::int64_t count = binaryInteger(data, position, m_integerWidth);
    const int vdc = m_vdcType == VdcType::Integer ? m_picture.integerWidth : binaryVdcWidth();
    const int realWidth = m_generalRealPrecision.exponentOrWholeWidth + m_generalRealPrecision.fractionWidth;
    validateSplineCounts(order, count, data.size() - position, vdc / 4, realWidth / 8, id == NurbId);
    Element value = readSpline(id, static_cast<int>(order), static_cast<int>(count),
        [&] { return binaryVdcPoint(data, position); },
        [&] { return binaryReal(data, position, m_generalRealPrecision); });
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected spline operands");
    return value;
}

PolyBezier StreamReader::bezier(std::int64_t continuity, VdcPointList points) const
{
    const BezierContinuity flag = static_cast<BezierContinuity>(continuity);
    if ((continuity != 1 && continuity != 2) || !validBezier(flag, std::visit([](const auto &list) { return list.size(); }, points)))
        fail(ReadErrorKind::Malformed, "Invalid Bezier continuity or point count");
    return {flag, std::move(points)};
}

PolyBezier StreamReader::clearBezier(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const std::int64_t continuity = clearInteger(clearOperand(parameters, position, false));
    clearPointSeparator(parameters, position);
    return bezier(continuity, clearPointList(parameters, 4, false, position, parameters.size()));
}

PolyBezier StreamReader::binaryBezier(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const std::int64_t continuity = binaryInteger(data, position, m_indexWidth);
    return bezier(continuity, binaryPointList(data, 4, position, data.size()));
}

Element StreamReader::clearArc(int id, const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    Element arc = readArc(id,
        [&] { return clearVdcPoint(parameters, position, true); },
        [&] {
            clearPointSeparator(parameters, position);
            return clearVdcOperand(clearOperand(parameters, position, false));
        },
        [&] {
            clearPointSeparator(parameters, position);
            return static_cast<ArcClosure>(clearEnumeration(
                clearOperand(parameters, position, false), {"PIE", "CHORD"}));
        });
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected arc operands");
    return arc;
}

Element StreamReader::binaryArc(int id, const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    Element arc = readArc(id,
        [&] { return binaryVdcPoint(data, position); },
        [&] { return binaryVdcOperand(data, position); },
        [&] { return static_cast<ArcClosure>(binaryEnumeration(binaryInteger(data, position, 16), 1)); });
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected arc operands");
    return arc;
}

void StreamReader::validateRadius(const NumericOperand &radius) const
{
    if (isNegative(radius))
        fail(ReadErrorKind::Malformed, "Radius must be nonnegative");
}

Circle StreamReader::clearCircle(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const VdcPoint center = clearVdcPoint(parameters, position, true);
    clearPointSeparator(parameters, position);
    const NumericOperand radius = clearVdcOperand(clearOperand(parameters, position, false));
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected circle operands");
    validateRadius(radius);
    return {center, radius};
}

Circle StreamReader::binaryCircle(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const VdcPoint center = binaryVdcPoint(data, position);
    const NumericOperand radius = binaryVdcOperand(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected circle operands");
    validateRadius(radius);
    return {center, radius};
}

Ellipse StreamReader::ellipse(const std::array<VdcPoint, 3> &points) const
{
    const bool distinct = std::visit([&points](const auto &center) {
        using PointType = std::decay_t<decltype(center)>;
        return distinctEllipsePoints(center, std::get<PointType>(points[1]), std::get<PointType>(points[2]));
    }, points[0]);
    if (!distinct)
        fail(ReadErrorKind::Malformed, "Ellipse points must be distinct");
    return {points[0], points[1], points[2]};
}

CharacterHeight StreamReader::clearCharacterHeight(const std::vector<ClearToken> &parameters) const
{
    if (parameters.size() != 1 || parameters.front().kind != ClearKind::Word)
        fail(ReadErrorKind::Malformed, "Expected one character height");
    const ClearToken &token = parameters.front();
    const NumericOperand value = clearVdcOperand(token);
    if (isNegative(value))
        fail(ReadErrorKind::Malformed, "Character height must be nonnegative");
    return {value};
}

CharacterHeight StreamReader::binaryCharacterHeight(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const NumericOperand value = binaryVdcOperand(data, position);
    if (position != data.size() || isNegative(value))
        fail(ReadErrorKind::Malformed, "Invalid character height operand");
    return {value};
}

AttributeSize StreamReader::size(SizeAttribute attribute, NumericOperand value) const
{
    if (isNegative(value))
        fail(ReadErrorKind::Malformed, "Size must be nonnegative");
    return {attribute, m_picture.sizeModes[static_cast<std::size_t>(attribute)], value};
}

std::uint32_t StreamReader::clearUnsignedColor(const ClearToken &token, std::uint32_t limit) const
{
    const std::int64_t value = clearInteger(token);
    if (value < 0 || static_cast<std::uint64_t>(value) > limit)
        fail(ReadErrorKind::Malformed, "Colour operand exceeds its active range");
    return static_cast<std::uint32_t>(value);
}

ColorIndex StreamReader::clearColorIndex(const ClearToken &token) const
{
    return {clearUnsignedColor(token, std::min(m_colorIndexLimit, m_maxColorIndex))};
}

ColorIndex StreamReader::binaryColorIndex(const std::vector<std::uint8_t> &data, std::size_t &position) const
{
    const std::uint32_t value = static_cast<std::uint32_t>(binaryBits(data, position, m_colorIndexWidth));
    if (value > m_maxColorIndex)
        fail(ReadErrorKind::Malformed, "Colour index exceeds the declared maximum");
    return {value};
}

DirectColor StreamReader::clearDirectColor(const std::vector<ClearToken> &parameters, std::size_t &position) const
{
    return clearDirectColor(parameters, position, m_colorComponentLimit);
}

DirectColor StreamReader::clearDirectColor(const std::vector<ClearToken> &parameters, std::size_t &position,
    std::uint32_t limit) const
{
    DirectColor color{clearUnsignedColor(clearOperand(parameters, position, position != 0), limit),
        clearUnsignedColor(clearOperand(parameters, position, true), limit),
        clearUnsignedColor(clearOperand(parameters, position, true), limit)};
    if (m_colorModel == ColorModel::CMYK)
        color.black = clearUnsignedColor(clearOperand(parameters, position, true), limit);
    return color;
}

DirectColor StreamReader::binaryDirectColor(const std::vector<std::uint8_t> &data, std::size_t &position) const
{
    DirectColor color{static_cast<std::uint32_t>(binaryBits(data, position, m_colorWidth)),
        static_cast<std::uint32_t>(binaryBits(data, position, m_colorWidth)),
        static_cast<std::uint32_t>(binaryBits(data, position, m_colorWidth))};
    if (m_colorModel == ColorModel::CMYK)
        color.black = static_cast<std::uint32_t>(binaryBits(data, position, m_colorWidth));
    return color;
}

std::size_t StreamReader::calibrationCount(std::int64_t count, std::size_t available) const
{
    if (count < 0 || static_cast<std::uint64_t>(count) > available)
        fail(ReadErrorKind::Malformed, "Calibration count exceeds available operands");
    return static_cast<std::size_t>(count);
}

ColorCalibrationSelection StreamReader::calibrationSelection(std::int64_t selection) const
{
    if (selection < 1)
        fail(ReadErrorKind::Malformed, "Invalid calibration selection");
    if (selection > 9)
        fail(ReadErrorKind::Unsupported, "Unrecognized registered calibration selection");
    return static_cast<ColorCalibrationSelection>(selection);
}

template<typename ReadReal, typename ReadCount, typename ReadComponent, typename ReadLocation>
ColorCalibration readCalibrationFields(ColorCalibrationSelection selection, ReadReal real, ReadCount count,
    ReadComponent component, ReadLocation location)
{
    ColorCalibration result;
    result.selection = selection;
    for (RealOperand &value : result.referenceWhite)
        value = real();
    for (RealOperand &value : result.matrix1)
        value = real();
    for (RealOperand &value : result.matrix2)
        value = real();
    const std::size_t lookupCount = count(6);
    for (auto &table : result.lookupTables)
        for (std::size_t i = 0; i < lookupCount; ++i)
            table.push_back({component(), component()});
    const std::size_t gridCount = count(7);
    for (std::size_t i = 0; i < gridCount; ++i)
        result.gridLocations.push_back(location());
    for (std::size_t i = 0; i < gridCount; ++i)
        result.gridValues.push_back({real(), real(), real()});
    return result;
}

ColorCalibration StreamReader::clearColorCalibration(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const auto operand = [&] () -> const ClearToken & {
        return clearOperand(parameters, position, position != 0);
    };
    const ColorCalibrationSelection selection = calibrationSelection(clearInteger(operand()));
    const ColorCalibration value = readCalibrationFields(selection,
        [&] { return clearGeneralReal(operand()); },
        [&](std::size_t group) {
            const std::int64_t count = clearInteger(operand());
            return calibrationCount(count, (parameters.size() - position) / group);
        },
        [&] { return clearUnsignedColor(operand(), m_colorComponentLimit); },
        [&] {
            DirectColor color{clearUnsignedColor(operand(), m_colorComponentLimit),
                clearUnsignedColor(operand(), m_colorComponentLimit), clearUnsignedColor(operand(), m_colorComponentLimit)};
            color.black = clearUnsignedColor(operand(), m_colorComponentLimit);
            return color;
        });
    if (position != parameters.size() || !validColorCalibration(value, m_colorModel))
        fail(ReadErrorKind::Malformed, "Invalid calibration for the active colour model");
    return value;
}

ColorCalibration StreamReader::binaryColorCalibration(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const ColorCalibrationSelection selection = calibrationSelection(binaryInteger(data, position, m_indexWidth));
    const auto component = [&] { return static_cast<std::uint32_t>(binaryBits(data, position, m_colorWidth)); };
    const ColorCalibration value = readCalibrationFields(selection,
        [&] { return binaryReal(data, position, m_generalRealPrecision); },
        [&](std::size_t group) {
            const std::int64_t count = binaryInteger(data, position, m_integerWidth);
            return calibrationCount(count, (data.size() - position) / group);
        },
        component,
        [&] { return DirectColor{component(), component(), component(), component()}; });
    if (position != data.size() || !validColorCalibration(value, m_colorModel))
        fail(ReadErrorKind::Malformed, "Invalid calibration for the active colour model");
    return value;
}

ColorModel StreamReader::setColorModel(std::int64_t ordinal)
{
    if (ordinal < 1)
        fail(ReadErrorKind::Malformed, "Invalid colour model");
    if (ordinal > 5)
        fail(ReadErrorKind::Unsupported, "Unrecognized registered colour model");
    if (m_hasColorModel || m_hasColorExtent)
        fail(ReadErrorKind::Malformed, "Specify COLOUR MODEL once before COLOUR VALUE EXTENT");
    m_hasColorModel = true;
    m_colorModel = static_cast<ColorModel>(ordinal);
    return m_colorModel;
}

Element StreamReader::clearColorDescriptor(int id, const std::vector<ClearToken> &parameters)
{
    if (id == ColorModelId)
        return setColorModel(clearSingleInteger(parameters));
    if (id == CVExtent)
    {
        std::size_t position = 0;
        if (!colorExtentUsesComponents(m_colorModel))
        {
            ColorScaleOffsetExtent extent;
            for (ColorScaleOffset &component : extent.components)
            {
                component.scale = clearGeneralReal(clearOperand(parameters, position, position != 0));
                component.offset = clearGeneralReal(clearOperand(parameters, position, true));
            }
            if (position != parameters.size())
                fail(ReadErrorKind::Malformed, "Unexpected scale and offset operands");
            m_hasColorExtent = true;
            return extent;
        }
        const DirectColor minimum = clearDirectColor(parameters, position);
        const DirectColor maximum = clearDirectColor(parameters, position);
        if (position != parameters.size())
            fail(ReadErrorKind::Malformed, "Unexpected component extent parameters");
        m_hasColorExtent = true;
        return ColorValueExtent{minimum, maximum};
    }
    if (parameters.size() != 1)
        fail(ReadErrorKind::Malformed, "Expected one colour precision or index limit");

    const std::uint32_t value = clearUnsignedColor(parameters.front(), id == MaxCInd ? m_colorIndexLimit : UINT32_MAX);
    if (id == ColPrec)
    {
        m_colorComponentLimit = value;
        return ColorPrecision{ClearTextColorLimit{value}};
    }
    if (id == CIndPrec)
    {
        m_colorIndexLimit = value;
        return ColorIndexPrecision{ClearTextColorLimit{value}};
    }
    m_maxColorIndex = value;
    return MaximumColorIndex{ColorIndex{value}};
}

Element StreamReader::binaryColorDescriptor(int id, const std::vector<std::uint8_t> &data)
{
    std::size_t position = 0;
    if (id == ColorModelId)
        return setColorModel(binarySingleInteger(data, m_indexWidth));
    if (id == CVExtent)
    {
        if (!colorExtentUsesComponents(m_colorModel))
        {
            ColorScaleOffsetExtent extent;
            for (ColorScaleOffset &component : extent.components)
            {
                component.scale = binaryReal(data, position, m_generalRealPrecision);
                component.offset = binaryReal(data, position, m_generalRealPrecision);
            }
            if (position != data.size())
                fail(ReadErrorKind::Malformed, "Unexpected scale and offset operands");
            m_hasColorExtent = true;
            return extent;
        }
        const DirectColor minimum = binaryDirectColor(data, position);
        const DirectColor maximum = binaryDirectColor(data, position);
        if (position != data.size())
            fail(ReadErrorKind::Malformed, "Unexpected component extent parameters");
        m_hasColorExtent = true;
        return ColorValueExtent{minimum, maximum};
    }
    if (id == MaxCInd)
    {
        const std::uint32_t value = static_cast<std::uint32_t>(binaryBits(data, position, m_colorIndexWidth));
        if (position != data.size())
            fail(ReadErrorKind::Malformed, "Unexpected maximum colour index parameters");
        m_maxColorIndex = value;
        return MaximumColorIndex{ColorIndex{value}};
    }
    const BinaryIntegerPrecision precision = binaryIntegerPrecision(data);
    if (id == ColPrec)
    {
        m_colorWidth = precision.width;
        return ColorPrecision{precision};
    }
    m_colorIndexWidth = precision.width;
    return ColorIndexPrecision{precision};
}

ColorMode StreamReader::clearColorMode(const std::vector<ClearToken> &parameters)
{
    if (parameters.size() != 1 || parameters.front().kind != ClearKind::Word)
        fail(ReadErrorKind::Malformed, "Expected one colour selection mode");
    const std::string &value = parameters.front().text;
    if (value != "DIRECT" && value != "INDEXED")
        fail(ReadErrorKind::Malformed, "Invalid clear-text colour mode");
    m_picture.colorMode = value == "DIRECT" ? ColorMode::Direct : ColorMode::Indexed;
    return m_picture.colorMode;
}

ColorMode StreamReader::binaryColorMode(const std::vector<std::uint8_t> &data)
{
    const std::int64_t mode = binarySingleInteger(data, 16);
    if (mode != 0 && mode != 1)
        fail(ReadErrorKind::Malformed, "Invalid binary colour mode");
    m_picture.colorMode = static_cast<ColorMode>(mode);
    return m_picture.colorMode;
}

BackgroundColor StreamReader::clearBackgroundColor(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const DirectColor color = clearDirectColor(parameters, position);
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected background colour parameters");
    return {color};
}

BackgroundColor StreamReader::binaryBackgroundColor(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const DirectColor color = binaryDirectColor(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected background colour parameters");
    return {color};
}

ColorAttribute StreamReader::clearColorAttribute(ColorAttributeKind kind, const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const ColorValue color = clearColorOperand(parameters, position, clearPictureColorLimit());
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected colour attribute parameters");
    return {kind, color};
}

ColorValue StreamReader::binaryColorOperand(const std::vector<std::uint8_t> &data, std::size_t &position) const
{
    if (m_picture.colorMode == ColorMode::Indexed)
        return binaryColorIndex(data, position);
    return binaryDirectColor(data, position);
}

ColorAttribute StreamReader::binaryColorAttribute(ColorAttributeKind kind, const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const ColorValue color = binaryColorOperand(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected colour attribute parameters");
    return {kind, color};
}

void StreamReader::validateColorTableSize(ColorIndex startIndex, std::size_t count, std::uint32_t limit) const
{
    limit = std::min(limit, m_maxColorIndex);
    if (count == 0 || startIndex.value > limit || count - 1 > limit - startIndex.value)
        fail(ReadErrorKind::Malformed, "Invalid colour table index range");
}

ColorTable StreamReader::clearColorTable(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const ColorIndex start = clearColorIndex(clearOperand(parameters, position, false));
    std::vector<DirectColor> colors;
    while (position < parameters.size())
        colors.push_back(clearDirectColor(parameters, position));
    validateColorTableSize(start, colors.size(), m_colorIndexLimit);
    return {start, std::move(colors)};
}

int StreamReader::patternTableIndex(std::int64_t value) const
{
    if (value <= 0 || value > std::numeric_limits<int>::max())
        fail(ReadErrorKind::Malformed, "Invalid pattern table index");
    return static_cast<int>(value);
}

PatternTable StreamReader::clearPatternTable(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const int index = patternTableIndex(clearInteger(clearOperand(parameters, position, false)));
    return {index, clearRasterGrid(parameters, position)};
}

std::uint32_t StreamReader::clearPictureColorLimit() const
{
    return m_picture.colorMode == ColorMode::Indexed ? m_colorIndexLimit : m_colorComponentLimit;
}

ColorValue StreamReader::clearColorOperand(const std::vector<ClearToken> &parameters,
    std::size_t &position, std::uint32_t limit) const
{
    if (m_picture.colorMode == ColorMode::Indexed)
        return ColorIndex{clearUnsignedColor(clearOperand(parameters, position, false),
            std::min(limit, m_maxColorIndex))};

    return clearDirectColor(parameters, position, limit);
}

ColorGrid StreamReader::clearRasterGrid(const std::vector<ClearToken> &parameters, std::size_t &position) const
{
    clearPointSeparator(parameters, position);
    const std::int64_t columns = clearInteger(clearOperand(parameters, position, false));
    clearPointSeparator(parameters, position);
    const std::int64_t rows = clearInteger(clearOperand(parameters, position, false));
    clearPointSeparator(parameters, position);
    const std::uint32_t precision = clearUnsignedColor(clearOperand(parameters, position, false), UINT32_MAX);
    if (!gridCellCount(columns, rows))
        fail(ReadErrorKind::Malformed, "Invalid clear-text raster dimensions");
    ColorGrid grid{static_cast<int>(columns), static_cast<int>(rows), precision, {}};
    const std::uint32_t limit = precision != 0 ? precision
        : clearPictureColorLimit();

    std::vector<ColorRun> runs;
    for (int row = 0; row < grid.rows; ++row)
    {
        clearPointSeparator(parameters, position);
        const bool grouped = parameters[position].kind == ClearKind::LeftParen;
        if (grouped)
            ++position;

        bool closed = false;
        for (int column = 0; column < grid.columns; ++column)
        {
            if (column != 0)
                clearPointSeparator(parameters, position);
            const ColorValue color = clearColorOperand(parameters, position, limit);
            closed = grouped && position < parameters.size() && parameters[position].kind == ClearKind::RightParen;
            runs.push_back({closed ? grid.columns - column : 1, color});
            if (closed)
            {
                ++position;
                break;
            }
        }
        if (grouped && !closed)
            fail(ReadErrorKind::Malformed, "Missing end of grouped raster row");
    }
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Extra clear-text raster cells");
    expandRasterRuns(grid, runs);
    return grid;
}

CellArray StreamReader::clearCellArray(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    return {clearVdcPoint(parameters, position, true), clearVdcPoint(parameters, position, true),
        clearVdcPoint(parameters, position, true), clearRasterGrid(parameters, position)};
}

void StreamReader::expandRasterRuns(ColorGrid &grid, const std::vector<ColorRun> &runs) const
{
    const std::size_t cellCount = *gridCellCount(grid.columns, grid.rows);
    if (cellCount > grid.cells.max_size())
        fail(ReadErrorKind::Malformed, "Raster cells exceed the supported array size");
    grid.cells.reserve(cellCount);
    for (const ColorRun &run : runs)
        grid.cells.insert(grid.cells.end(), run.count, run.color);
}

void StreamReader::binaryRasterHeader(const std::vector<std::uint8_t> &data, std::size_t &position,
    ColorGrid &grid, int &width) const
{
    const std::int64_t columns = binaryInteger(data, position, m_integerWidth);
    const std::int64_t rows = binaryInteger(data, position, m_integerWidth);
    const std::int64_t precision = binaryInteger(data, position, m_integerWidth);
    if (!gridCellCount(columns, rows) || precision < 0
        || (precision != 0 && !isRasterWidth(static_cast<std::uint32_t>(precision))))
        fail(ReadErrorKind::Malformed, "Invalid binary raster dimensions or local precision");
    grid.columns = static_cast<int>(columns);
    grid.rows = static_cast<int>(rows);
    grid.localPrecision = static_cast<std::uint32_t>(precision);
    width = precision != 0 ? static_cast<int>(precision)
        : (m_picture.colorMode == ColorMode::Indexed ? m_colorIndexWidth : m_colorWidth);
}

void StreamReader::binaryCellRuns(RasterBitReader &bits, ColorGrid &grid, int width) const
{
    std::vector<ColorRun> runs;
    const std::uint32_t signBit = std::uint32_t{1} << (m_integerWidth - 1);
    for (int row = 0; row < grid.rows; ++row)
    {
        std::uint32_t remaining = grid.columns;
        while (remaining != 0)
        {
            const std::uint32_t count = bits.read(m_integerWidth);
            if (count == 0 || count >= signBit || count > remaining)
                fail(ReadErrorKind::Malformed, "Invalid binary cell run count");
            runs.push_back({static_cast<int>(count), bits.readColor(width, m_picture.colorMode, m_maxColorIndex, m_colorModel)});
            remaining -= count;
        }
        bits.align(row != grid.rows - 1);
    }
    if (!bits.atEnd())
        fail(ReadErrorKind::Malformed, "Extra data after binary cell runs");
    expandRasterRuns(grid, runs);
}

CellArray StreamReader::binaryCellArray(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    CellArray array{binaryVdcPoint(data, position), binaryVdcPoint(data, position),
        binaryVdcPoint(data, position), {}};
    int width = 0;
    binaryRasterHeader(data, position, array.grid, width);
    const std::int64_t representation = binaryInteger(data, position, 16);
    if (representation != 0 && representation != 1)
        fail(ReadErrorKind::Malformed, "Invalid binary cell representation");

    try
    {
        RasterBitReader bits(data, position);
        bits.align(true);
        if (representation == 0)
        {
            binaryCellRuns(bits, array.grid, width);
            return array;
        }
        const std::uint64_t rowBits = static_cast<std::uint64_t>(array.grid.columns) * rasterColorBits(width);
        const std::uint64_t rowBytes = rasterByteCount(rowBits);
        const std::uint64_t stride = rowBytes + rowBytes % 2;
        const std::size_t remaining = data.size() - bits.position();
        if (remaining < rowBytes || (remaining - rowBytes) / stride < static_cast<std::uint64_t>(array.grid.rows - 1))
            fail(ReadErrorKind::Malformed, "Incomplete packed binary cell array");
        const std::uint64_t packedBytes = stride * (array.grid.rows - 1) + rowBytes;
        if (remaining != packedBytes && (rowBytes % 2 == 0 || remaining - packedBytes != 1))
            fail(ReadErrorKind::Malformed, "Unexpected packed binary cell array length");
        const std::size_t count = *gridCellCount(array.grid.columns, array.grid.rows);
        if (count > array.grid.cells.max_size())
            fail(ReadErrorKind::Malformed, "Packed binary cells exceed the supported array size");
        array.grid.cells.reserve(count);
        for (int row = 0; row < array.grid.rows; ++row)
        {
            for (int column = 0; column < array.grid.columns; ++column)
                array.grid.cells.push_back(bits.readColor(width, m_picture.colorMode, m_maxColorIndex, m_colorModel));
            bits.align(row != array.grid.rows - 1);
        }
        if (bits.position() != data.size())
            fail(ReadErrorKind::Malformed, "Extra data after the packed binary cell array");
    }
    catch (const std::out_of_range &error)
    {
        fail(ReadErrorKind::Malformed, error.what());
    }
    return array;
}

int StreamReader::rasterColorBits(int width) const
{
    return width * (m_picture.colorMode == ColorMode::Indexed ? 1 : static_cast<int>(directColorComponentCount(m_colorModel)));
}

PatternTable StreamReader::binaryPatternTable(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const int index = patternTableIndex(binaryInteger(data, position, m_indexWidth));
    PatternTable pattern{index, {}};
    int width = 0;
    binaryRasterHeader(data, position, pattern.grid, width);
    const std::size_t count = *gridCellCount(pattern.grid.columns, pattern.grid.rows);
    const int colorBits = rasterColorBits(width);
    if (count > std::numeric_limits<std::uint64_t>::max() / colorBits
        || rasterByteCount(static_cast<std::uint64_t>(count) * colorBits) != data.size() - position
        || count > pattern.grid.cells.max_size())
        fail(ReadErrorKind::Malformed, "Invalid binary pattern table cell count");

    try
    {
        RasterBitReader bits(data, position);
        pattern.grid.cells.reserve(count);
        for (std::size_t i = 0; i < count; ++i)
            pattern.grid.cells.push_back(bits.readColor(width, m_picture.colorMode, m_maxColorIndex, m_colorModel));
    }
    catch (const std::out_of_range &error)
    {
        fail(ReadErrorKind::Malformed, error.what());
    }
    return pattern;
}

ColorTable StreamReader::binaryColorTable(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const ColorIndex start = binaryColorIndex(data, position);
    const std::size_t entrySize = directColorComponentCount(m_colorModel) * static_cast<std::size_t>(m_colorWidth / 8);
    if ((data.size() - position) % entrySize != 0)
        fail(ReadErrorKind::Malformed, "Incomplete binary colour table entry");
    const std::size_t count = (data.size() - position) / entrySize;
    const std::uint32_t limit = static_cast<std::uint32_t>((std::uint64_t{1} << m_colorIndexWidth) - 1);
    validateColorTableSize(start, count, limit);

    std::vector<DirectColor> colors;
    colors.reserve(count);
    while (position < data.size())
        colors.push_back(binaryDirectColor(data, position));
    return {start, std::move(colors)};
}

Element StreamReader::bundle(std::int64_t index, std::int64_t type, const AttributeSize &size,
    const ColorValue &color) const
{
    if (size.attribute == SizeAttribute::LineWidth)
        return LineRepresentation{index, type, size, color};
    if (size.attribute == SizeAttribute::MarkerSize)
        return MarkerRepresentation{index, type, size, color};
    return EdgeRepresentation{index, type, size, color};
}

Element StreamReader::clearTextOrFillBundle(int id, const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const auto operand = [&]() -> const ClearToken & {
        clearPointSeparator(parameters, position);
        return clearOperand(parameters, position, false);
    };
    const std::int64_t index = attributeIndex(clearInteger(clearOperand(parameters, position, false)), true);
    const auto color = [&] {
        clearPointSeparator(parameters, position);
        return clearColorOperand(parameters, position, clearPictureColorLimit());
    };
    Element result;
    if (id == TRep)
    {
        const std::int64_t fontIndex = attributeIndex(clearInteger(operand()), true);
        const TextPrecision precision = static_cast<TextPrecision>(clearEnumeration(operand(), {"STRING", "CHAR", "STROKE"}));
        const double expansion = clearGeneralReal(operand());
        const double spacing = clearGeneralReal(operand());
        if (expansion < 0)
            fail(ReadErrorKind::Malformed, "Text expansion must be nonnegative");
        result = TextRepresentation{index, fontIndex, precision, expansion, spacing, color()};
    }
    else
    {
        const int ordinal = clearEnumeration(operand(), {"HOLLOW", "SOLID", "PAT", "HATCH", "EMPTY", "GEOPAT", "INTERP"});
        if (ordinal > maximumInteriorStyle(m_metafileVersion))
            fail(ReadErrorKind::Malformed, "Interior style requires metafile version three");
        const InteriorStyle style = static_cast<InteriorStyle>(ordinal);
        const ColorValue fill = color();
        const std::int64_t hatch = attributeIndex(clearInteger(operand()), false);
        const std::int64_t pattern = attributeIndex(clearInteger(operand()), true);
        result = FillRepresentation{index, style, fill, hatch, pattern};
    }
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected bundle representation operands");
    return result;
}

Element StreamReader::binaryTextOrFillBundle(int id, const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const auto indexOperand = [&](bool positive) {
        return attributeIndex(binaryInteger(data, position, m_indexWidth), positive);
    };
    const std::int64_t index = indexOperand(true);
    Element result;
    if (id == TRep)
    {
        const std::int64_t fontIndex = indexOperand(true);
        const TextPrecision precision = static_cast<TextPrecision>(binaryEnumeration(binaryInteger(data, position, 16), 2));
        const RealOperand expansion = binaryReal(data, position, m_generalRealPrecision);
        const RealOperand spacing = binaryReal(data, position, m_generalRealPrecision);
        if (isNegative(expansion))
            fail(ReadErrorKind::Malformed, "Text expansion must be nonnegative");
        result = TextRepresentation{index, fontIndex, precision, expansion, spacing, binaryColorOperand(data, position)};
    }
    else
    {
        const InteriorStyle style = static_cast<InteriorStyle>(binaryEnumeration(binaryInteger(data, position, 16), maximumInteriorStyle(m_metafileVersion)));
        const ColorValue color = binaryColorOperand(data, position);
        const std::int64_t hatch = indexOperand(false);
        const std::int64_t pattern = indexOperand(true);
        result = FillRepresentation{index, style, color, hatch, pattern};
    }
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected bundle representation operands");
    return result;
}

std::size_t StreamReader::hatchLineCount(std::int64_t count, std::size_t available) const
{
    if (count <= 0 || static_cast<std::uint64_t>(count) > available)
        fail(ReadErrorKind::Malformed, "Invalid hatch line count");
    return static_cast<std::size_t>(count);
}

void StreamReader::validateHatch(const HatchStyleDefinition &definition) const
{
    if (definition.index >= 0 || isNegative(definition.dutyCycle)
        || std::any_of(definition.gaps.begin(), definition.gaps.end(), [](std::int64_t gap) { return gap <= 0; })
        || std::any_of(definition.lineTypes.begin(), definition.lineTypes.end(), [](std::int64_t type) { return type == 0; }))
        fail(ReadErrorKind::Malformed, "Invalid hatch style definition");
}

HatchStyleDefinition StreamReader::clearHatchDefinition(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const auto operand = [&]() -> const ClearToken & {
        clearPointSeparator(parameters, position);
        return clearOperand(parameters, position, false);
    };
    HatchStyleDefinition result{};
    result.index = clearInteger(operand());
    result.style = static_cast<HatchStyle>(clearEnumeration(operand(), {"PARALLEL", "CROSSHATCH"}));
    result.mode = m_picture.sizeModes[3];
    for (NumericOperand &coordinate : result.directions)
        coordinate = clearSizeOperand(SizeAttribute::Interior, operand());
    result.dutyCycle = clearSizeOperand(SizeAttribute::Interior, operand());
    const std::int64_t count = clearInteger(operand());
    const std::size_t lines = hatchLineCount(count, (parameters.size() - position) / 2);
    for (std::size_t i = 0; i < lines; ++i)
        result.gaps.push_back(clearInteger(operand()));
    for (std::size_t i = 0; i < lines; ++i)
        result.lineTypes.push_back(clearInteger(operand()));
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected hatch definition operands");
    validateHatch(result);
    return result;
}

HatchStyleDefinition StreamReader::binaryHatchDefinition(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    HatchStyleDefinition result{};
    result.index = binaryInteger(data, position, m_indexWidth);
    result.style = static_cast<HatchStyle>(binaryEnumeration(binaryInteger(data, position, 16), 1));
    result.mode = m_picture.sizeModes[3];
    for (NumericOperand &coordinate : result.directions)
        coordinate = binarySizeOperand(SizeAttribute::Interior, data, position);
    result.dutyCycle = binarySizeOperand(SizeAttribute::Interior, data, position);
    const std::int64_t count = binaryInteger(data, position, m_integerWidth);
    const std::size_t lines = hatchLineCount(count, (data.size() - position) / ((m_integerWidth + m_indexWidth) / 8));
    for (std::size_t i = 0; i < lines; ++i)
        result.gaps.push_back(binaryInteger(data, position, m_integerWidth));
    for (std::size_t i = 0; i < lines; ++i)
        result.lineTypes.push_back(binaryInteger(data, position, m_indexWidth));
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected hatch definition operands");
    validateHatch(result);
    return result;
}

void StreamReader::validateGeometricPattern(const GeometricPatternDefinition &pattern) const
{
    if (pattern.index <= 0 || !distinctVdcPoints(pattern.first, pattern.second))
        fail(ReadErrorKind::Malformed, "Invalid geometric pattern index or extent");
    if (!m_segments.contains(pattern.segment) || m_segments.active == pattern.segment)
        fail(ReadErrorKind::Malformed, "Geometric pattern refers to an undefined segment");
}

GeometricPatternDefinition StreamReader::clearGeometricPattern(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const std::int64_t index = clearInteger(clearOperand(parameters, position, false));
    clearPointSeparator(parameters, position);
    const std::int64_t segment = clearName(clearOperand(parameters, position, false));
    const GeometricPatternDefinition pattern{index, segment,
        clearVdcPoint(parameters, position, true), clearVdcPoint(parameters, position, true)};
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected geometric pattern operands");
    validateGeometricPattern(pattern);
    return pattern;
}

GeometricPatternDefinition StreamReader::binaryGeometricPattern(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const std::int64_t index = binaryInteger(data, position, m_indexWidth);
    const std::int64_t segment = binaryName(data, position);
    const GeometricPatternDefinition pattern{index, segment, binaryVdcPoint(data, position), binaryVdcPoint(data, position)};
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected geometric pattern operands");
    validateGeometricPattern(pattern);
    return pattern;
}

void StreamReader::validateLineDefinition(const LineAndEdgeTypeDefinition &definition) const
{
    if (definition.type >= 0 || isNegative(definition.repeatLength) || definition.dashes.empty()
        || std::any_of(definition.dashes.begin(), definition.dashes.end(),
            [](std::int64_t dash) { return dash < 0; }))
        fail(ReadErrorKind::Malformed, "Invalid line and edge type definition");
}

LineAndEdgeTypeDefinition StreamReader::clearLineDefinition(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const std::int64_t type = clearInteger(clearOperand(parameters, position, false));
    clearPointSeparator(parameters, position);
    const NumericOperand length = clearSizeOperand(SizeAttribute::LineWidth, clearOperand(parameters, position, false));
    LineAndEdgeTypeDefinition definition{type, m_picture.sizeModes[0], length, {}};
    while (position < parameters.size())
    {
        clearPointSeparator(parameters, position);
        definition.dashes.push_back(clearInteger(clearOperand(parameters, position, false)));
    }
    validateLineDefinition(definition);
    return definition;
}

LineAndEdgeTypeDefinition StreamReader::binaryLineDefinition(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const std::int64_t type = binaryInteger(data, position, m_indexWidth);
    const NumericOperand length = binarySizeOperand(SizeAttribute::LineWidth, data, position);
    LineAndEdgeTypeDefinition definition{type, m_picture.sizeModes[0], length, {}};
    while (position < data.size())
        definition.dashes.push_back(binaryInteger(data, position, m_integerWidth));
    validateLineDefinition(definition);
    return definition;
}

Element StreamReader::clearBundle(SizeAttribute attribute, const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const std::int64_t index = attributeIndex(clearInteger(clearOperand(parameters, position, false)), true);
    clearPointSeparator(parameters, position);
    const std::int64_t type = attributeIndex(clearInteger(clearOperand(parameters, position, false)), false);
    clearPointSeparator(parameters, position);
    const AttributeSize dimensions = size(attribute, clearSizeOperand(attribute, clearOperand(parameters, position, false)));
    clearPointSeparator(parameters, position);
    const ColorValue color = clearColorOperand(parameters, position, clearPictureColorLimit());
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected bundle representation operands");
    return bundle(index, type, dimensions, color);
}

Element StreamReader::binaryBundle(SizeAttribute attribute, const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const std::int64_t index = attributeIndex(binaryInteger(data, position, m_indexWidth), true);
    const std::int64_t type = attributeIndex(binaryInteger(data, position, m_indexWidth), false);
    const AttributeSize dimensions = size(attribute, binarySizeOperand(attribute, data, position));
    const ColorValue color = binaryColorOperand(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected bundle representation operands");
    return bundle(index, type, dimensions, color);
}

DeviceViewport StreamReader::clearViewport(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    DeviceViewport viewport{m_picture.viewportMode, {}};
    if (viewport.mode == DeviceViewportMode::Fraction)
    {
        const auto coordinate = [this](const ClearToken &token) { return clearGeneralReal(token); };
        viewport.corners = RealViewportCorners{clearPoint<RealVdcCoordinate>(parameters, position, coordinate),
            clearPoint<RealVdcCoordinate>(parameters, position, coordinate)};
    }
    else
    {
        const auto coordinate = [this](const ClearToken &token) { return clearInteger(token); };
        viewport.corners = IntegerViewportCorners{clearPoint<std::int64_t>(parameters, position, coordinate),
            clearPoint<std::int64_t>(parameters, position, coordinate)};
    }
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected viewport operands");
    return viewport;
}

DeviceViewport StreamReader::binaryViewport(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    DeviceViewport viewport{m_picture.viewportMode, {}};
    if (viewport.mode == DeviceViewportMode::Fraction)
    {
        const auto coordinate = [&] { return binaryReal(data, position, m_generalRealPrecision); };
        viewport.corners = RealViewportCorners{RealViewportPoint{coordinate(), coordinate()},
            RealViewportPoint{coordinate(), coordinate()}};
    }
    else
    {
        const auto coordinate = [&] { return binaryInteger(data, position, m_integerWidth); };
        viewport.corners = IntegerViewportCorners{Point<std::int64_t>{coordinate(), coordinate()},
            Point<std::int64_t>{coordinate(), coordinate()}};
    }
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected viewport operands");
    return viewport;
}

DeviceViewportSpecification StreamReader::clearViewportMode(const std::vector<ClearToken> &parameters)
{
    std::size_t position = 0;
    const DeviceViewportMode mode = static_cast<DeviceViewportMode>(clearEnumeration(
        clearOperand(parameters, position, false), {"FRACTION", "MM", "PHYDEVCOORD"}));
    clearPointSeparator(parameters, position);
    const double scale = clearReal(clearOperand(parameters, position, false));
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected viewport specification operands");
    m_picture.viewportMode = mode;
    return {mode, scale};
}

DeviceViewportSpecification StreamReader::binaryViewportMode(const std::vector<std::uint8_t> &data)
{
    std::size_t position = 0;
    const DeviceViewportMode mode = static_cast<DeviceViewportMode>(binaryEnumeration(binaryInteger(data, position, 16), 2));
    const double scale = binaryFloating(data, position, m_scalingWidth);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected viewport specification operands");
    m_picture.viewportMode = mode;
    return {mode, scale};
}

DeviceViewportMapping StreamReader::clearViewportMapping(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const bool forced = clearEnumeration(clearOperand(parameters, position, false), {"NOTFORCED", "FORCED"}) != 0;
    clearPointSeparator(parameters, position);
    const ViewportHorizontalAlignment horizontal = static_cast<ViewportHorizontalAlignment>(clearEnumeration(
        clearOperand(parameters, position, false), {"LEFT", "CTR", "RIGHT"}));
    clearPointSeparator(parameters, position);
    const ViewportVerticalAlignment vertical = static_cast<ViewportVerticalAlignment>(clearEnumeration(
        clearOperand(parameters, position, false), {"BOTTOM", "CTR", "TOP"}));
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected viewport mapping operands");
    return {forced, horizontal, vertical};
}

DeviceViewportMapping StreamReader::binaryViewportMapping(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const bool forced = binaryEnumeration(binaryInteger(data, position, 16), 1) != 0;
    const ViewportHorizontalAlignment horizontal =
        static_cast<ViewportHorizontalAlignment>(binaryEnumeration(binaryInteger(data, position, 16), 2));
    const ViewportVerticalAlignment vertical =
        static_cast<ViewportVerticalAlignment>(binaryEnumeration(binaryInteger(data, position, 16), 2));
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected viewport mapping operands");
    return {forced, horizontal, vertical};
}

PictureScaling StreamReader::clearScaling(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const std::string &name = clearOperand(parameters, position, false).text;
    if (name != "METRIC" && name != "ABSTRACT")
        fail(ReadErrorKind::Malformed, "Invalid clear-text SCALING MODE");
    const double factor = clearReal(clearOperand(parameters, position, true));
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected SCALING MODE parameters");
    return {name == "METRIC" ? ScalingMode::Metric : ScalingMode::Abstract, factor};
}

PictureScaling StreamReader::binaryScaling(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const std::int64_t mode = binaryInteger(data, position, 16);
    if (mode != 0 && mode != 1)
        fail(ReadErrorKind::Malformed, "Invalid binary SCALING MODE");
    const double factor = binaryFloating(data, position, m_scalingWidth);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected SCALING MODE parameters");
    return {static_cast<ScalingMode>(mode), factor};
}

Element StreamReader::clearTransparencyControl(int id, const std::vector<ClearToken> &parameters)
{
    if (id == Transp)
    {
        m_picture.transparentBackground = clearEnumeration(clearSingleOperand(parameters), {"OFF", "ON"}) != 0;
        return Transparency{m_picture.transparentBackground};
    }
    std::size_t position = 0;
    bool enabled = false;
    if (id == TranspCellColor)
    {
        enabled = clearEnumeration(clearOperand(parameters, position, false), {"OFF", "ON"}) != 0;
        clearPointSeparator(parameters, position);
    }
    const ColorValue color = clearColorOperand(parameters, position, clearPictureColorLimit());
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected transparency operands");
    if (id == TranspCellColor)
        return TransparentCellColor{enabled, color};
    m_picture.auxiliaryColor = color;
    return AuxiliaryColor{color};
}

Element StreamReader::binaryTransparencyControl(int id, const std::vector<std::uint8_t> &data)
{
    if (id == Transp)
    {
        m_picture.transparentBackground = binaryEnumeration(binarySingleInteger(data, 16), 1) != 0;
        return Transparency{m_picture.transparentBackground};
    }
    std::size_t position = 0;
    const bool enabled = id == TranspCellColor && binaryEnumeration(binaryInteger(data, position, 16), 1) != 0;
    const ColorValue color = binaryColorOperand(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected transparency operands");
    if (id == TranspCellColor)
        return TransparentCellColor{enabled, color};
    m_picture.auxiliaryColor = color;
    return AuxiliaryColor{color};
}

ClippingModeControl StreamReader::setClippingMode(int id, ClippingMode mode)
{
    if (id == LineClipMode)
        m_picture.clippingModes.line = mode;
    else if (id == MarkerClipMode)
        m_picture.clippingModes.marker = mode;
    else
        m_picture.clippingModes.edge = mode;
    return {static_cast<ClippingTarget>(id - LineClipMode), mode};
}

ClipIndicator StreamReader::clearClipIndicator(const std::vector<ClearToken> &parameters)
{
    if (parameters.size() != 1 || parameters.front().kind != ClearKind::Word)
        fail(ReadErrorKind::Malformed, "Expected a clear-text CLIP INDICATOR");
    const std::string &value = parameters.front().text;
    if (value != "ON" && value != "OFF")
        fail(ReadErrorKind::Malformed, "Invalid clear-text CLIP INDICATOR");
    m_picture.clippingEnabled = value == "ON";
    return ClipIndicator{m_picture.clippingEnabled};
}

ClipIndicator StreamReader::binaryClipIndicator(const std::vector<std::uint8_t> &data)
{
    const std::int64_t value = binarySingleInteger(data, 16);
    if (value != 0 && value != 1)
        fail(ReadErrorKind::Malformed, "Invalid binary CLIP INDICATOR");
    m_picture.clippingEnabled = value == 1;
    return ClipIndicator{m_picture.clippingEnabled};
}

std::optional<ElementId> clearTextElementListId(std::string_view name)
{
    // Alternate clear-text commands name the same element in an element list.
    if (name == "MFDEFAULTS" || name == "ENDMFDEFAULTS")
        return ElementId{1, MfDefRep};
    if (name == "INCRLINE")
        return ElementId{4, PolyLine};
    if (name == "INCRDISJTLINE")
        return ElementId{4, Dis_Poly};
    if (name == "INCRMARKER")
        return ElementId{4, PolyMarker};
    if (name == "INCRPOLYGON")
        return ElementId{4, C_Polygon};
    if (name == "INCRPOLYGONSET")
        return ElementId{4, Poly_Set};
    if (name == "INCRSYMBOL")
        return ElementId{4, PolySymbolId};
    return clearTextElementId(name);
}

MetafileElementList StreamReader::clearElementList(std::string_view names) const
{
    MetafileElementList list;
    bool needsName = false;
    while (!names.empty())
    {
        if (isClearSpace(names.front()))
        {
            names.remove_prefix(1);
            continue;
        }
        if (names.front() == ',')
        {
            if (needsName || list.entries.empty())
                fail(ReadErrorKind::Malformed, "Missing element list name");
            names.remove_prefix(1);
            needsName = true;
            continue;
        }
        std::string name;
        while (!names.empty() && !isClearSpace(names.front()) && names.front() != ',')
        {
            if (!isClearNull(names.front()))
                name.push_back(upperAscii(names.front()));
            names.remove_prefix(1);
        }
        if (const std::optional<MetafileElementSet> set = clearTextMetafileElementSet(name))
            list.entries.emplace_back(*set);
        else if (const std::optional<ElementId> element = clearTextElementListId(name))
            list.entries.emplace_back(*element);
        else
            fail(ReadErrorKind::Unsupported, "Unsupported element list name");
        needsName = false;
    }
    if (needsName)
        fail(ReadErrorKind::Malformed, "Missing element list name");
    return list;
}

Element StreamReader::primitiveContext(int id, std::int64_t name)
{
    std::map<std::int64_t, PrimitiveControlState> &contexts =
        m_segments.active ? m_segmentContexts : m_pictureContexts;
    if (id == SavePrimCtx)
    {
        contexts.insert_or_assign(name, PrimitiveControlState{m_picture.clippingEnabled, defaultClipRectangle(),
            m_picture.clippingModes, m_picture.auxiliaryColor, m_picture.transparentBackground, m_picture.pickIdentifier});
        return SavePrimitiveContext{name};
    }
    const auto saved = contexts.find(name);
    if (saved == contexts.end())
        fail(ReadErrorKind::Malformed, "Primitive context was not saved in this scope");
    const PrimitiveControlState &controls = saved->second;
    m_picture.clippingEnabled = controls.clippingEnabled;
    m_picture.clipRectangle = controls.clipRectangle;
    m_picture.clippingModes = controls.clippingModes;
    m_picture.auxiliaryColor = controls.auxiliaryColor;
    m_picture.transparentBackground = controls.transparentBackground;
    m_picture.pickIdentifier = controls.pickIdentifier;
    // Restoring attribute values does not change the encoding modes for future operands.
    return RestorePrimitiveContext{name, controls};
}

PickIdentifier StreamReader::pickIdentifier(std::int64_t name)
{
    m_picture.pickIdentifier = name;
    return {name};
}

std::int64_t StreamReader::clearName(const ClearToken &token) const
{
    const std::int64_t name = clearInteger(token);
    if (name < m_nameRange.minimum || name > m_nameRange.maximum)
        fail(ReadErrorKind::Malformed, "Name exceeds the declared range");
    return name;
}

std::int64_t StreamReader::binaryName(const std::vector<std::uint8_t> &data, std::size_t &position) const
{
    return binaryInteger(data, position, m_namePrecision);
}

SegmentTransform StreamReader::clearSegmentMatrix(const std::vector<ClearToken> &parameters, std::size_t &position) const
{
    SegmentTransform matrix;
    for (RealOperand &coefficient : matrix.linear)
    {
        clearPointSeparator(parameters, position);
        coefficient = clearGeneralReal(clearOperand(parameters, position, false));
    }
    matrix.translation = clearVdcPoint(parameters, position, false);
    return matrix;
}

SegmentTransform StreamReader::binarySegmentMatrix(const std::vector<std::uint8_t> &data, std::size_t &position) const
{
    SegmentTransform matrix;
    for (RealOperand &coefficient : matrix.linear)
        coefficient = binaryReal(data, position, m_generalRealPrecision);
    matrix.translation = binaryVdcPoint(data, position);
    return matrix;
}

void StreamReader::validateSegmentReference(std::int64_t name) const
{
    if (!m_segments.contains(name) || m_segments.active == name)
        fail(ReadErrorKind::Malformed, "COPY SEGMENT requires an existing, closed segment");
    if (m_applications.hasContextIndependentFrame() && m_segments.definedInPictureBody(name))
        fail(ReadErrorKind::Malformed, "COPY SEGMENT in a context-independent application structure requires a descriptor segment");
}

void StreamReader::validateSegmentAttribute(int id, std::int64_t name) const
{
    if (!m_segments.allowsAttribute(id, name))
        fail(ReadErrorKind::Malformed, "Segment attribute must define the open segment before its contents");
}

Element StreamReader::segmentPriority(int id, std::int64_t name, std::int64_t value) const
{
    if (value < 0)
        fail(ReadErrorKind::Malformed, "Segment priority must be nonnegative");
    if (id == SegDispPri)
        return SegmentDisplayPriority{name, value};
    return SegmentPickPriority{name, value};
}

Element StreamReader::clearSegmentAttribute(int id, const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const std::int64_t name = clearName(clearOperand(parameters, position, false));
    validateSegmentAttribute(id, name);
    Element result;
    if (id == SegTran)
        result = SegmentTransformation{name, clearSegmentMatrix(parameters, position)};
    else
    {
        clearPointSeparator(parameters, position);
        const ClearToken &operand = clearOperand(parameters, position, false);
        if (id == SegHigl)
            result = SegmentHighlighting{name, clearEnumeration(operand, {"NORMAL", "HIGHL"}) != 0};
        else
            result = segmentPriority(id, name, clearInteger(operand));
    }
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected segment attribute operands");
    return result;
}

Element StreamReader::binarySegmentAttribute(int id, const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const std::int64_t name = binaryName(data, position);
    validateSegmentAttribute(id, name);
    Element result;
    if (id == SegTran)
        result = SegmentTransformation{name, binarySegmentMatrix(data, position)};
    else if (id == SegHigl)
        result = SegmentHighlighting{name, binaryEnumeration(binaryInteger(data, position, 16), 1) != 0};
    else
        result = segmentPriority(id, name, binaryInteger(data, position, m_integerWidth));
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected segment attribute operands");
    return result;
}

Element StreamReader::clearSegmentControl(int id, const std::vector<ClearToken> &parameters) const
{
    if (id == ClipInh)
        return static_cast<ClipInheritance>(clearEnumeration(clearSingleOperand(parameters), {"STLIST", "INTERSECTION"}));
    std::size_t position = 0;
    if (id == CopySeg)
    {
        const std::int64_t name = clearName(clearOperand(parameters, position, false));
        validateSegmentReference(name);
        SegmentTransform matrix = clearSegmentMatrix(parameters, position);
        clearPointSeparator(parameters, position);
        const bool apply = clearEnumeration(clearOperand(parameters, position, false), {"NO", "YES"}) != 0;
        if (position != parameters.size())
            fail(ReadErrorKind::Malformed, "Unexpected COPY SEGMENT operands");
        return CopySegment{name, std::move(matrix), apply};
    }
    std::vector<InheritanceSelector> selectors;
    while (position < parameters.size())
    {
        if (position != 0)
            clearPointSeparator(parameters, position);
        const ClearToken &token = clearOperand(parameters, position, false);
        if (position == parameters.size())
        {
            if (selectors.empty())
                break;
            const auto source = static_cast<InheritanceSource>(clearEnumeration(token, {"STLIST", "SEG"}));
            return InheritanceFilter{std::move(selectors), source};
        }
        const std::optional<InheritanceSelector> selector = inheritanceSelector(token.text);
        if (!selector)
            fail(ReadErrorKind::Malformed, "Invalid inheritance selector");
        selectors.push_back(*selector);
    }
    fail(ReadErrorKind::Malformed, "Missing inheritance selector or setting");
}

Element StreamReader::binarySegmentControl(int id, const std::vector<std::uint8_t> &data) const
{
    if (id == ClipInh)
        return static_cast<ClipInheritance>(binaryEnumeration(binarySingleInteger(data, 16), 1));
    std::size_t position = 0;
    if (id == CopySeg)
    {
        const std::int64_t name = binaryName(data, position);
        validateSegmentReference(name);
        SegmentTransform matrix = binarySegmentMatrix(data, position);
        const bool apply = binaryEnumeration(binaryInteger(data, position, 16), 1) != 0;
        if (position != data.size())
            fail(ReadErrorKind::Malformed, "Unexpected COPY SEGMENT operands");
        return CopySegment{name, std::move(matrix), apply};
    }
    if (data.size() < 4 || data.size() % 2 != 0)
        fail(ReadErrorKind::Malformed, "Invalid inheritance filter operand count");
    std::vector<InheritanceSelector> selectors;
    while (position + 2 < data.size())
        selectors.push_back(static_cast<InheritanceSelector>(binaryEnumeration(binaryInteger(data, position, 16), 86)));
    const auto source = static_cast<InheritanceSource>(binaryEnumeration(binaryInteger(data, position, 16), 1));
    return InheritanceFilter{std::move(selectors), source};
}

BeginSegment StreamReader::beginSegment(std::int64_t name)
{
    if (m_segments.contains(name))
        fail(ReadErrorKind::Malformed, "Duplicate segment name");
    const SegmentScope scope = m_phase == Phase::PictureBody ? SegmentScope::PictureBody
        : m_phase == Phase::PictureDescriptor ? SegmentScope::PictureDescriptor : SegmentScope::MetafileDescriptor;
    m_segments.begin(name, scope);
    m_segmentContexts.clear();
    return {name};
}

EndSegment StreamReader::endSegment(bool hasParameters)
{
    if (hasParameters)
        fail(ReadErrorKind::Malformed, "END SEGMENT takes no operands");
    if (m_phase == Phase::MetafileDescriptor)
        m_defaultPicture = m_picture;
    m_segments.active.reset();
    return {};
}

SegmentPriorityExtent StreamReader::segmentPriorityExtent(std::int64_t minimum, std::int64_t maximum) const
{
    if (minimum < 0 || maximum < minimum)
        fail(ReadErrorKind::Malformed, "Invalid segment priority extent");
    return {minimum, maximum};
}

BeginProtectionRegion StreamReader::beginProtectionRegion(std::int64_t index)
{
    if (index <= 0)
        fail(ReadErrorKind::Malformed, "Protection region index must be positive");
    m_primitiveScope = PrimitiveScope::ProtectionRegion;
    return {index};
}

EndProtectionRegion StreamReader::endProtectionRegion(bool hasParameters)
{
    if (hasParameters)
        fail(ReadErrorKind::Malformed, "END PROTECTION REGION takes no operands");
    m_primitiveScope = PrimitiveScope::None;
    return {};
}

ProtectionRegionIndicator StreamReader::protectionRegion(std::int64_t index, std::int64_t mode) const
{
    if (index <= 0 || mode < 1 || mode > 3)
        fail(ReadErrorKind::Malformed, "Invalid protection region indicator");
    return {index, static_cast<ProtectionRegionMode>(mode)};
}

Element StreamReader::compoundElement(bool hasParameters)
{
    if (hasParameters)
        fail(ReadErrorKind::Malformed, "Compound path delimiter takes no operands");
    const int id = m_element->elementId;
    m_primitiveScope = nextPrimitiveScope(m_primitiveScope, 0, id);
    switch (id)
    {
    case B_CompoundLine: return BeginCompoundLine{};
    case E_CompoundLine: return EndCompoundLine{};
    case B_CompoundTextPath: return BeginCompoundTextPath{};
    default: return EndCompoundTextPath{};
    }
}

template<typename ReadInteger, typename ReadReal>
TileArrayDefinition StreamReader::readTileArray(VdcPoint position, TilePathDirection path, TileLineDirection line,
    ReadInteger integer, ReadReal real) const
{
    TileArrayDefinition definition{std::move(position), path, line, {}, {}};
    definition.path.tiles = integer();
    definition.line.tiles = integer();
    definition.path.cellsPerTile = integer();
    definition.line.cellsPerTile = integer();
    definition.path.cellSize = real();
    definition.line.cellSize = real();
    definition.path.imageOffset = integer();
    definition.line.imageOffset = integer();
    definition.path.imageCells = integer();
    definition.line.imageCells = integer();
    return definition;
}

BeginTileArray StreamReader::beginTileArray(TileArrayDefinition definition)
{
    if (!validTileArray(definition))
        fail(ReadErrorKind::Malformed, "Invalid tile array directions, sizes, or image bounds");
    m_tileArray = definition;
    m_tilesRemaining = tileArrayCount(definition);
    m_primitiveScope = PrimitiveScope::TileArray;
    return {std::move(definition)};
}

EndTileArray StreamReader::endTileArray(bool hasParameters)
{
    if (hasParameters || m_tilesRemaining != 0)
        fail(ReadErrorKind::Malformed, "END TILE ARRAY has operands or is missing tiles");
    m_primitiveScope = PrimitiveScope::None;
    m_tileArray.reset();
    return {};
}

TileCompression StreamReader::tileCompression(std::int64_t value) const
{
    if (value < 0 || value > INT32_MAX)
        fail(ReadErrorKind::Malformed, "Tile compression index is out of range");
    const TileCompression compression = static_cast<TileCompression>(value);
    if (isRegisteredTileCompression(compression))
        fail(ReadErrorKind::Unsupported, "Registered tile compression requires its method specification");
    return compression;
}

TileBitstream StreamReader::clearTileBits(const std::vector<ClearToken> &parameters, std::size_t position) const
{
    TileBitstream bits{{}, 0};
    for (; position < parameters.size(); ++position)
    {
        const ClearToken &token = parameters[position];
        if (token.kind != ClearKind::Word)
            fail(ReadErrorKind::Malformed, "Invalid clear-text bitstream token");
        for (char digit : token.text)
        {
            const int nibble = digit >= '0' && digit <= '9' ? digit - '0'
                : digit >= 'A' && digit <= 'F' ? digit - 'A' + 10 : -1;
            if (nibble < 0)
                fail(ReadErrorKind::Malformed, "Non-hexadecimal tile bitstream");
            if (bits.bitCount % 8 == 0)
                bits.bytes.push_back(static_cast<std::uint8_t>(nibble << 4));
            else
                bits.bytes.back() |= static_cast<std::uint8_t>(nibble);
            bits.bitCount += 4;
        }
    }
    return bits;
}

void StreamReader::finishTile(TilePayload &payload, const TileColorFormat &format, unsigned alignment) const
{
    if (!m_tileArray)
        fail(ReadErrorKind::Malformed, "A tile requires an open tile array");
    try
    {
        payload.cells.bitCount = validateTilePayload(payload, *m_tileArray, format, alignment);
        payload.cells.bytes.resize(payload.cells.bitCount / 8 + (payload.cells.bitCount % 8 != 0));
    }
    catch (const std::invalid_argument &error)
    {
        fail(ReadErrorKind::Malformed, error.what());
    }
}

Element StreamReader::clearTile(int id, const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const TileCompression compression = tileCompression(clearInteger(clearOperand(parameters, position, false)));
    const std::int64_t padding = clearInteger(clearOperand(parameters, position, true));
    std::uint32_t precision = 0;
    ColorValue background, foreground;
    if (id == BitonalTileId)
    {
        clearPointSeparator(parameters, position);
        background = clearColorOperand(parameters, position, clearPictureColorLimit());
        clearPointSeparator(parameters, position);
        foreground = clearColorOperand(parameters, position, clearPictureColorLimit());
    }
    else
        precision = clearUnsignedColor(clearOperand(parameters, position, true), UINT32_MAX);
    clearPointSeparator(parameters, position);
    const std::string record = clearQuotedOperand(parameters, position);
    StructuredDataRecord metadata = clearSdr(record, parameters[position - 1].quote, 0);
    TilePayload payload{compression, padding, std::move(metadata), clearTileBits(parameters, position)};
    TileColorFormat format{1, 1, 1};
    if (id == TileId)
    {
        const bool indexed = m_picture.colorMode == ColorMode::Indexed;
        const std::uint32_t limit = precision == 0 ? clearPictureColorLimit() : precision;
        format = {static_cast<unsigned>(componentBitWidth(limit)),
            indexed ? 1u : static_cast<unsigned>(directColorComponentCount(m_colorModel)),
            indexed ? std::min(limit, m_maxColorIndex) : limit};
    }
    finishTile(payload, format, 4);
    if (id == BitonalTileId)
        return BitonalTile{std::move(payload), background, foreground};
    return ColorTile{std::move(payload), precision};
}

Element StreamReader::binaryTile(int id, const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const TileCompression compression = tileCompression(binaryInteger(data, position, m_indexWidth));
    const std::int64_t padding = binaryInteger(data, position, m_integerWidth);
    std::uint32_t precision = 0;
    ColorValue background, foreground;
    if (id == BitonalTileId)
    {
        background = binaryColorOperand(data, position);
        foreground = binaryColorOperand(data, position);
    }
    else
    {
        const std::int64_t number = binaryInteger(data, position, m_integerWidth);
        if (number < 0 || number > 32)
            fail(ReadErrorKind::Malformed, "Invalid tile colour precision");
        precision = static_cast<std::uint32_t>(number);
    }
    StructuredDataRecord metadata = binarySdr(binaryString(data, position), 0);
    const std::size_t bitstreamBytes = data.size() - position;
    if (bitstreamBytes % 2 != 0)
        fail(ReadErrorKind::Malformed, "Binary tile bitstream requires 16-bit words");
    TilePayload payload{compression, padding, std::move(metadata),
        {std::vector<std::uint8_t>(data.begin() + position, data.end()), bitstreamBytes * 8}};
    TileColorFormat format{1, 1, 1};
    if (id == TileId)
    {
        const bool indexed = m_picture.colorMode == ColorMode::Indexed;
        format = {static_cast<unsigned>(effectiveTileColorWidth(precision)),
            indexed ? 1u : static_cast<unsigned>(directColorComponentCount(m_colorModel)),
            indexed ? m_maxColorIndex : UINT32_MAX};
    }
    finishTile(payload, format, 16);
    if (id == BitonalTileId)
        return BitonalTile{std::move(payload), background, foreground};
    return ColorTile{std::move(payload), precision};
}

int StreamReader::effectiveTileColorWidth(std::uint32_t precision) const
{
    if (precision == 0)
        return m_picture.colorMode == ColorMode::Indexed ? m_colorIndexWidth : m_colorWidth;
    if (!isRasterWidth(precision))
        fail(ReadErrorKind::Malformed, "Invalid tile colour precision");
    return static_cast<int>(precision);
}

BeginApplicationStructure StreamReader::beginApplication(std::string identifier, std::string type,
    ApplicationInheritance inheritance)
{
    if (!m_applications.canBegin(identifier, type, inheritance))
        fail(ReadErrorKind::Malformed, "Invalid application structure identity or inheritance");
    m_applications.begin(identifier, type, inheritance, m_textOpen);
    m_applicationContext.begin(m_applications.current(), m_picture);
    return {std::move(identifier), std::move(type), inheritance};
}

BeginApplicationStructureBody StreamReader::beginApplicationBody(bool hasParameters) const
{
    if (hasParameters)
        fail(ReadErrorKind::Malformed, "BEGIN APPLICATION STRUCTURE BODY takes no operands");
    return {};
}

EndApplicationStructure StreamReader::endApplication(bool hasParameters)
{
    if (hasParameters)
        fail(ReadErrorKind::Malformed, "END APPLICATION STRUCTURE takes no operands");
    m_applicationContext.end(m_applications.current(), m_picture);
    m_applications.end();
    return {};
}

BeginApplicationStructure StreamReader::clearApplication(const std::vector<ClearToken> &parameters)
{
    std::size_t position = 0;
    std::string identifier = clearQuotedOperand(parameters, position);
    clearPointSeparator(parameters, position);
    std::string type = clearQuotedOperand(parameters, position);
    const ApplicationInheritance inheritance = static_cast<ApplicationInheritance>(
        clearEnumeration(clearOperand(parameters, position, true), {"STLIST", "APS"}));
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected BEGIN APPLICATION STRUCTURE operands");
    return beginApplication(std::move(identifier), std::move(type), inheritance);
}

BeginApplicationStructure StreamReader::binaryApplication(const std::vector<std::uint8_t> &data)
{
    std::size_t position = 0;
    std::string identifier = binaryString(data, position);
    std::string type = binaryString(data, position);
    const ApplicationInheritance inheritance = static_cast<ApplicationInheritance>(
        binaryEnumeration(binaryInteger(data, position, 16), 1));
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected BEGIN APPLICATION STRUCTURE operands");
    return beginApplication(std::move(identifier), std::move(type), inheritance);
}

ApplicationStructureAttribute StreamReader::clearApplicationAttribute(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    std::string type = clearQuotedOperand(parameters, position);
    clearPointSeparator(parameters, position);
    const std::string payload = clearQuotedOperand(parameters, position);
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected application structure attribute operands");
    return {std::move(type), clearSdr(payload, parameters[position - 1].quote, 0)};
}

ApplicationStructureAttribute StreamReader::binaryApplicationAttribute(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    std::string type = binaryString(data, position);
    const std::string payload = binaryString(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected application structure attribute operands");
    return {std::move(type), binarySdr(payload, 0)};
}

BeginTileArray StreamReader::clearTileArray(const std::vector<ClearToken> &parameters)
{
    std::size_t position = 0;
    VdcPoint origin = clearVdcPoint(parameters, position, true);
    const auto integer = [&] { return clearInteger(clearOperand(parameters, position, true)); };
    const std::int64_t path = integer();
    const std::int64_t line = integer();
    if (path < 0 || path > 270 || path % 90 != 0 || (line != 90 && line != 270))
        fail(ReadErrorKind::Malformed, "Invalid tile array direction");
    TileArrayDefinition definition = readTileArray(std::move(origin), static_cast<TilePathDirection>(path / 90),
        line == 90 ? TileLineDirection::Degrees90 : TileLineDirection::Degrees270,
        integer, [&] { return clearGeneralReal(clearOperand(parameters, position, true)); });
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected tile array operands");
    return beginTileArray(std::move(definition));
}

BeginTileArray StreamReader::binaryTileArray(const std::vector<std::uint8_t> &data)
{
    std::size_t position = 0;
    VdcPoint origin = binaryVdcPoint(data, position);
    const TilePathDirection path = static_cast<TilePathDirection>(binaryEnumeration(binaryInteger(data, position, 16), 3));
    const TileLineDirection line = static_cast<TileLineDirection>(binaryEnumeration(binaryInteger(data, position, 16), 1));
    TileArrayDefinition definition = readTileArray(std::move(origin), path, line,
        [&] { return binaryInteger(data, position, m_integerWidth); },
        [&] { return binaryReal(data, position, m_generalRealPrecision); });
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected tile array operands");
    return beginTileArray(std::move(definition));
}

Element StreamReader::figureElement(bool hasParameters)
{
    if (hasParameters)
        fail(ReadErrorKind::Malformed, "Figure delimiter or control takes no operands");
    const int id = m_element->elementId;
    const int elementClass = m_element->elementClass;
    m_primitiveScope = nextPrimitiveScope(m_primitiveScope, elementClass, id);
    if (elementClass == 3)
        return NewRegion{};
    if (elementClass == 4)
        return ConnectingEdge{};
    if (id == B_Figure)
        return BeginFigure{};
    return EndFigure{};
}

void StreamReader::validatePlacement()
{
    const int elementClass = m_element->elementClass;
    const int id = m_element->elementId;
    const int scopeVersion = scopeElementVersion(elementClass, id);
    if (scopeVersion > 1 && m_metafileVersion < scopeVersion)
    {
        if (m_hasVersion || (elementClass != 1 && !m_inDefaults))
            fail(ReadErrorKind::Malformed, "Element requires a later metafile version");
        m_requiredMetafileVersion = std::max(scopeVersion, m_requiredMetafileVersion);
    }
    if (elementClass == 0 && id == B_TileArray && m_segments.active)
        fail(ReadErrorKind::Malformed, "A tile array cannot appear in a segment");
    if (isTileElement(elementClass, id) && m_tilesRemaining == 0)
        fail(ReadErrorKind::Malformed, "Tile exceeds the array's declared count");
    if (!m_applications.allows(elementClass, id, m_phase == Phase::PictureBody,
        m_segments.active.has_value(), m_primitiveScope != PrimitiveScope::None, m_textOpen))
        fail(ReadErrorKind::Malformed, "Element is out of place in an application structure");
    if (!allowsPrimitiveScope(m_primitiveScope, elementClass, id))
        fail(ReadErrorKind::Malformed, "Element is illegal in the current primitive scope");
    if (elementClass == 2 && isVersionTwoPictureDescriptor(id))
    {
        if (m_hasVersion && m_metafileVersion < 2)
            fail(ReadErrorKind::Malformed, "Picture descriptor requires metafile version 2 or later");
        m_requiredMetafileVersion = std::max(2, m_requiredMetafileVersion);
    }
    if (m_inDefaults)
    {
        if (!isMetafileDefaultElement(elementClass, id))
            fail(ReadErrorKind::Malformed, "Illegal element in metafile defaults");
        return;
    }
    if (elementClass == 4 && id == Circ_C_Reversed && m_metafileVersion < 2)
        fail(ReadErrorKind::Malformed, "CIRCULAR ARC CENTRE REVERSED requires metafile version 2 or later");
    if (elementClass == 4 && id == App_Text && !m_textOpen)
        fail(ReadErrorKind::Malformed, "APPEND TEXT requires an open text run");
    if (m_textOpen && !allowsTextContinuation(elementClass, id) && !isApplicationElement(elementClass, id))
        fail(ReadErrorKind::Malformed, "Element is illegal before the final APPEND TEXT");
    if (elementClass == 0 && id == No_Op)
        return;
    if (elementClass == 0 && id == B_Seg)
    {
        if (m_segments.active || !(m_phase == Phase::MetafileDescriptor || m_phase == Phase::PictureBody
            || (m_phase == Phase::PictureDescriptor && m_metafileVersion >= 3)))
            fail(ReadErrorKind::Malformed, "BEGIN SEGMENT is illegal in the current state");
        return;
    }
    if (elementClass == 0 && id == E_Seg && !m_segments.active)
        fail(ReadErrorKind::Malformed, "END SEGMENT requires an open segment");
    if (m_segments.active)
    {
        const bool delimiter = elementClass == 0 && (id == E_Seg || isPrimitiveScopeDelimiter(id) || id == No_Op);
        const bool mode = elementClass == 2 && (id == ColSelMode || isSizeSpecificationModeElement(id));
        if (!delimiter && !mode && elementClass < 3)
            fail(ReadErrorKind::Malformed, "Element is illegal inside a segment");
        return;
    }
    if (elementClass == 8 && m_phase != Phase::PictureBody)
        fail(ReadErrorKind::Malformed, "Segment control requires a picture body or open segment");
    bool valid = m_phase != Phase::BeforeBegin;
    if (elementClass == 0)
    {
        switch (id)
        {
        case B_Mf:
            valid = m_phase == Phase::BeforeBegin;
            break;
        case E_Mf:
        case B_Pic:
            valid = m_phase == Phase::MetafileDescriptor || m_phase == Phase::BetweenPictures;
            break;
        case B_Pic_Body:
            valid = m_phase == Phase::PictureDescriptor;
            break;
        case E_Pic:
        case B_Figure:
        case E_Figure:
        case B_ProtRegion:
        case E_ProtRegion:
        case B_CompoundLine:
        case E_CompoundLine:
        case B_CompoundTextPath:
        case E_CompoundTextPath:
        case B_TileArray:
        case E_TileArray:
        case B_Application:
        case B_ApplicationBody:
        case E_Application:
            valid = m_phase == Phase::PictureBody;
            break;
        }
    }
    else if (elementClass == 1)
    {
        valid = m_phase == Phase::MetafileDescriptor;
        if ((id == MfVersion && m_hasVersion) || (id == MfElList && m_hasElementList))
            fail(ReadErrorKind::Malformed, "Duplicate required metafile descriptor");
    }
    else if (elementClass == 2)
        valid = m_phase == Phase::PictureDescriptor
            || (m_phase == Phase::PictureBody && m_metafileVersion >= 2 && (isSizeSpecificationModeElement(id) || id == ColSelMode));
    else if (elementClass >= 3 && elementClass <= 5)
        valid = m_phase == Phase::PictureBody
            || (elementClass == 3 && id == TranspCellColor && m_phase == Phase::PictureDescriptor);

    if (!valid)
        fail(ReadErrorKind::Malformed, "CGM element is out of order");
}

void StreamReader::requireDescriptor() const
{
    if (!m_hasVersion || !m_hasElementList)
        fail(ReadErrorKind::Malformed, "Missing required metafile descriptor");
}

BeginMetafile StreamReader::beginMetafile(std::string identifier)
{
    m_phase = Phase::MetafileDescriptor;
    return BeginMetafile{std::move(identifier)};
}

EndMetafile StreamReader::endMetafile(bool hasParameters)
{
    if (hasParameters)
        fail(ReadErrorKind::Malformed, "Unexpected END METAFILE parameters");
    requireDescriptor();
    m_phase = Phase::Complete;
    return EndMetafile{};
}

BeginPicture StreamReader::beginPicture(std::string identifier)
{
    requireDescriptor();
    m_applications.nextPicture();
    m_segments.localNames.clear();
    m_pictureContexts.clear();
    m_phase = Phase::PictureDescriptor;
    m_picture = m_defaultPicture;
    return BeginPicture{std::move(identifier)};
}

BeginPictureBody StreamReader::beginPictureBody(bool hasParameters)
{
    if (hasParameters)
        fail(ReadErrorKind::Malformed, "Unexpected BEGIN PICTURE BODY parameters");
    m_phase = Phase::PictureBody;
    m_applicationContext.startPicture(m_picture);
    return BeginPictureBody{m_picture.clippingEnabled, defaultClipRectangle(), m_picture.clippingModes};
}

EndPicture StreamReader::endPicture(bool hasParameters)
{
    if (hasParameters)
        fail(ReadErrorKind::Malformed, "Unexpected END PICTURE parameters");
    m_phase = Phase::BetweenPictures;
    return EndPicture{};
}

MetafileElementList StreamReader::metafileElementList(MetafileElementList list)
{
    const int required = minimumElementListVersion(list.entries);
    if (required == 0)
        fail(ReadErrorKind::Malformed, "Unknown CGM element list entry");
    if (m_hasVersion && m_metafileVersion < required)
        fail(ReadErrorKind::Malformed, "Element list requires a later CGM metafile version");

    for (const MetafileElementEntry &entry : list.entries)
    {
        if (const ElementId *element = std::get_if<ElementId>(&entry))
            list.elements.push_back(*element);
    }
    m_requiredMetafileVersion = std::max(m_requiredMetafileVersion, required);
    m_hasElementList = true;
    return list;
}

MetafileVersion StreamReader::metafileVersion(std::int64_t version)
{
    if (version < 1 || version > 4)
        fail(ReadErrorKind::Unsupported, "Unsupported CGM metafile version");
    if (version < m_requiredMetafileVersion)
        fail(ReadErrorKind::Malformed, "Metafile descriptors require a later CGM version");
    m_metafileVersion = static_cast<int>(version);
    m_hasVersion = true;
    return MetafileVersion{m_metafileVersion};
}

std::uint64_t StreamReader::binaryBits(const std::vector<std::uint8_t> &data,
    std::size_t &position, int width) const
{
    const std::size_t octets = static_cast<std::size_t>(width / 8);
    if (data.size() - position < octets)
        fail(ReadErrorKind::Malformed, "Incomplete binary numeric operand");

    std::uint64_t value = 0;
    for (std::size_t i = 0; i < octets; ++i)
        value = (value << 8) | data[position++];
    return value;
}

std::int64_t StreamReader::binaryInteger(const std::vector<std::uint8_t> &data,
    std::size_t &position, int width) const
{
    const std::int64_t value = static_cast<std::int64_t>(binaryBits(data, position, width));
    const std::int64_t sign = std::int64_t{1} << (width - 1);
    return value >= sign ? value - 2 * sign : value;
}

std::int64_t StreamReader::binarySingleInteger(const std::vector<std::uint8_t> &data, int width) const
{
    std::size_t position = 0;
    const std::int64_t value = binaryInteger(data, position, width);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected binary integer parameters");
    return value;
}

BinaryIntegerPrecision StreamReader::binaryIntegerPrecision(const std::vector<std::uint8_t> &data) const
{
    const std::int64_t width = binarySingleInteger(data, m_integerWidth);
    if (!isSupportedBinaryIntegerWidth(width))
        fail(ReadErrorKind::Malformed, "Unsupported binary integer precision");
    return {static_cast<int>(width)};
}

BinaryRealPrecision StreamReader::binaryRealPrecision(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const std::int64_t representation = binaryInteger(data, position, 16);
    const std::int64_t exponent = binaryInteger(data, position, m_integerWidth);
    const std::int64_t fraction = binaryInteger(data, position, m_integerWidth);
    const RealPrecision format = static_cast<RealPrecision>(representation);
    if (position != data.size() || !isSupportedBinaryRealPrecision(format, exponent, fraction))
        fail(ReadErrorKind::Malformed, "Invalid binary real precision");
    return {format, static_cast<int>(exponent), static_cast<int>(fraction)};
}

VdcType StreamReader::binaryVdcType(const std::vector<std::uint8_t> &data)
{
    const std::int64_t type = binarySingleInteger(data, 16);
    if (type != 0 && type != 1)
        fail(ReadErrorKind::Malformed, "Invalid binary VDC type");
    m_vdcType = static_cast<VdcType>(type);
    return m_vdcType;
}

VdcIntegerPrecision StreamReader::binaryVdcIntegerPrecision(const std::vector<std::uint8_t> &data)
{
    const BinaryIntegerPrecision precision = binaryIntegerPrecision(data);
    if (!isSupportedBinaryVdcIntegerWidth(precision.width))
        fail(ReadErrorKind::Malformed, "Invalid binary VDC integer precision");
    m_picture.integerWidth = precision.width;
    return VdcIntegerPrecision{precision};
}

template<typename Coordinate, typename ReadCoordinate>
std::vector<Point<Coordinate>> StreamReader::binaryPoints(std::size_t start, std::size_t end,
    int coordinateWidth, std::size_t minimum, ReadCoordinate readCoordinate) const
{
    const std::size_t pairSize = static_cast<std::size_t>(2 * (coordinateWidth / 8));
    const std::size_t dataSize = end - start;
    if (dataSize / pairSize < minimum || dataSize % pairSize != 0)
        fail(ReadErrorKind::Malformed, "Invalid binary point list size");

    std::vector<Point<Coordinate>> points;
    points.reserve(dataSize / pairSize);
    std::size_t position = start;
    while (position < end)
        points.push_back({readCoordinate(position), readCoordinate(position)});
    return points;
}

int StreamReader::binaryVdcWidth() const
{
    if (m_vdcType == VdcType::Integer)
        return m_picture.integerWidth;
    return m_picture.realPrecision.exponentOrWholeWidth + m_picture.realPrecision.fractionWidth;
}

VdcPointList StreamReader::binaryPointList(const std::vector<std::uint8_t> &data, std::size_t minimum) const
{
    return binaryPointList(data, minimum, 0, data.size());
}

VdcPointList StreamReader::binaryPointList(const std::vector<std::uint8_t> &data, std::size_t minimum,
    std::size_t start, std::size_t end) const
{
    if (m_vdcType == VdcType::Real)
    {
        return binaryPoints<RealVdcCoordinate>(start, end, binaryVdcWidth(), minimum,
            [this, &data](std::size_t &position) { return binaryRealVdcCoordinate(data, position); });
    }
    return binaryPoints<std::int64_t>(start, end, m_picture.integerWidth, minimum,
        [this, &data](std::size_t &position) { return binaryInteger(data, position, m_picture.integerWidth); });
}

RealVdcCoordinate StreamReader::binaryRealVdcCoordinate(const std::vector<std::uint8_t> &data,
    std::size_t &position) const
{
    return binaryReal(data, position, m_picture.realPrecision);
}

RealVdcCoordinate StreamReader::binaryReal(const std::vector<std::uint8_t> &data, std::size_t &position,
    BinaryRealPrecision precision) const
{
    const int firstWidth = precision.exponentOrWholeWidth;
    const int secondWidth = precision.fractionWidth;
    if (precision.representation == RealPrecision::Fixed)
    {
        const std::int32_t whole = static_cast<std::int32_t>(binaryInteger(data, position, firstWidth));
        const std::uint32_t fraction = static_cast<std::uint32_t>(binaryBits(data, position, secondWidth));
        return FixedPointReal{whole, fraction << (32 - secondWidth)};
    }

    return binaryFloating(data, position, firstWidth + secondWidth);
}

double StreamReader::binaryFloating(const std::vector<std::uint8_t> &data,
    std::size_t &position, int width) const
{
    static_assert(sizeof(float) == sizeof(std::uint32_t) && std::numeric_limits<float>::is_iec559);
    static_assert(sizeof(double) == sizeof(std::uint64_t) && std::numeric_limits<double>::is_iec559);
    const std::uint64_t bits = binaryBits(data, position, width);
    double value;
    if (width == 32)
    {
        const std::uint32_t floatBits = static_cast<std::uint32_t>(bits);
        float single;
        std::memcpy(&single, &floatBits, sizeof(single));
        value = single;
    }
    else
        std::memcpy(&value, &bits, sizeof(value));
    if (!std::isfinite(value))
        fail(ReadErrorKind::Malformed, "Nonfinite binary real operand");
    return value;
}

MetafileElementList StreamReader::binaryElementList(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const std::int64_t count = binaryInteger(data, position, m_integerWidth);
    const std::size_t pairSize = static_cast<std::size_t>(2 * (m_indexWidth / 8));
    if (count < 0 || (data.size() - position) % pairSize != 0 ||
        static_cast<std::uint64_t>(count) != (data.size() - position) / pairSize)
        fail(ReadErrorKind::Malformed, "Invalid binary element list count");
    MetafileElementList list;
    list.entries.reserve(static_cast<std::size_t>(count));
    for (std::int64_t i = 0; i < count; ++i)
    {
        const std::int64_t elementClass = binaryInteger(data, position, m_indexWidth);
        const std::int64_t id = binaryInteger(data, position, m_indexWidth);
        if (elementClass == -1)
        {
            const std::optional<MetafileElementSet> set = metafileElementSet(id);
            if (!set)
                fail(ReadErrorKind::Malformed, "Unknown binary element list set");
            list.entries.emplace_back(*set);
        }
        else
        {
            if (elementClass < 0 || elementClass > 15 || id < 0 || id > 127)
                fail(ReadErrorKind::Malformed, "Invalid binary element list ID");
            list.entries.emplace_back(ElementId{static_cast<int>(elementClass), static_cast<int>(id)});
        }
    }
    return list;
}

StructuredDataRecord StreamReader::decodeStructuredDataRecord(std::string_view encoded) const
{
    return m_encoding == Encoding::Binary ? binarySdr(encoded, 0) : clearSdr(encoded, 0, 0);
}

SdrType StreamReader::sdrType(std::int64_t ordinal) const
{
    if (ordinal < 1 || ordinal > 22 || ordinal == 7)
        fail(ReadErrorKind::Malformed, "Invalid SDR member type");
    if (ordinal == static_cast<int>(SdrType::Bitstream) || ordinal == static_cast<int>(SdrType::ColorList))
        fail(ReadErrorKind::Unsupported, "SDR operand requires element-specific framing");
    return static_cast<SdrType>(ordinal);
}

std::size_t StreamReader::sdrCount(std::int64_t count, std::size_t remaining) const
{
    if (count < 0 || static_cast<std::uint64_t>(count) > remaining)
        fail(ReadErrorKind::Malformed, "SDR operand count exceeds the payload");
    return static_cast<std::size_t>(count);
}

StructuredDataRecord StreamReader::binarySdr(std::string_view encoded, std::size_t depth) const
{
    if (depth >= maxSdrDepth || encoded.size() > maxSdrBytes)
        fail(ReadErrorKind::Malformed, "SDR nesting or byte limit exceeded");
    const std::vector<std::uint8_t> data(encoded.begin(), encoded.end());
    StructuredDataRecord record;
    std::size_t position = 0;
    while (position < data.size())
    {
        const SdrType type = sdrType(binaryInteger(data, position, m_indexWidth));
        const std::int64_t count = binaryInteger(data, position, m_integerWidth);
        const std::size_t operands = sdrCount(count, data.size() - position);
        SdrMember member{type, {}};
        for (std::size_t i = 0; i < operands; ++i)
            member.values.push_back(binarySdrOperand(type, data, position, depth));
        record.members.push_back(std::move(member));
    }
    return record;
}

SdrValue StreamReader::binarySdrOperand(SdrType type, const std::vector<std::uint8_t> &data,
    std::size_t &position, std::size_t depth) const
{
    switch (type)
    {
    case SdrType::Record:
        return std::make_shared<const StructuredDataRecord>(binarySdr(binaryString(data, position), depth + 1));
    case SdrType::ColorIndex: return binaryColorIndex(data, position);
    case SdrType::DirectColor: return binaryDirectColor(data, position);
    case SdrType::Name: return binaryName(data, position);
    case SdrType::Enumeration: return binaryInteger(data, position, 16);
    case SdrType::Integer: return binaryInteger(data, position, m_integerWidth);
    case SdrType::Integer8: return binaryInteger(data, position, 8);
    case SdrType::Integer16: return binaryInteger(data, position, 16);
    case SdrType::Integer32: return binaryInteger(data, position, 32);
    case SdrType::Index: return binaryInteger(data, position, m_indexWidth);
    case SdrType::Real: return binaryReal(data, position, m_generalRealPrecision);
    case SdrType::String:
    case SdrType::FixedString: return binaryString(data, position);
    case SdrType::ViewportCoordinate:
        if (m_picture.viewportMode == DeviceViewportMode::Fraction)
            return binaryReal(data, position, m_generalRealPrecision);
        return binaryInteger(data, position, m_integerWidth);
    case SdrType::Vdc:
        if (m_vdcType == VdcType::Real)
            return binaryRealVdcCoordinate(data, position);
        return binaryInteger(data, position, m_picture.integerWidth);
    case SdrType::ColorComponent: return binaryBits(data, position, m_colorWidth);
    case SdrType::Unsigned8: return binaryBits(data, position, 8);
    case SdrType::Unsigned16: return binaryBits(data, position, 16);
    case SdrType::Unsigned32: return binaryBits(data, position, 32);
    default: fail(ReadErrorKind::Unsupported, "SDR operand requires element-specific framing");
    }
}

std::vector<ClearToken> StreamReader::tokenizeSdr(std::string_view encoded) const
{
    if (encoded.size() > maxSdrBytes)
        fail(ReadErrorKind::Malformed, "SDR byte limit exceeded");
    std::istringstream stream(std::string(encoded) + ';');
    StreamReader lexer(stream, Encoding::ClearText);
    std::vector<ClearToken> tokens;
    try
    {
        for (;;)
        {
            ClearToken token = lexer.clearToken();
            if (token.kind == ClearKind::Terminator)
            {
                if (lexer.m_location.offset != encoded.size() + 1)
                    fail(ReadErrorKind::Malformed, "Unexpected terminator in an SDR");
                break;
            }
            if (token.kind != ClearKind::Word && token.kind != ClearKind::String && token.kind != ClearKind::Comma)
                fail(ReadErrorKind::Malformed, "Unexpected clear-text SDR token");
            if (!tokens.empty() && token.kind != ClearKind::Comma && tokens.back().kind != ClearKind::Comma
                && !token.softSeparator)
                fail(ReadErrorKind::Malformed, "Missing clear-text SDR separator");
            tokens.push_back(std::move(token));
        }
    }
    catch (const ReadError &)
    {
        fail(ReadErrorKind::Malformed, "Invalid clear-text SDR framing");
    }
    return tokens;
}

StructuredDataRecord StreamReader::clearSdr(std::string_view encoded, char outerQuote, std::size_t depth) const
{
    if (depth >= maxSdrDepth || encoded.size() > maxSdrBytes)
        fail(ReadErrorKind::Malformed, "SDR nesting or byte limit exceeded");
    const std::vector<ClearToken> tokens = tokenizeSdr(encoded);

    StructuredDataRecord record;
    std::size_t position = 0;
    while (position < tokens.size())
    {
        const SdrType type = sdrType(clearInteger(clearOperand(tokens, position, !record.members.empty())));
        const std::int64_t count = clearInteger(clearOperand(tokens, position, true));
        const std::size_t operands = sdrCount(count, tokens.size() - position);
        SdrMember member{type, {}};
        for (std::size_t i = 0; i < operands; ++i)
            member.values.push_back(clearSdrOperand(type, tokens, position, outerQuote, depth));
        record.members.push_back(std::move(member));
    }
    return record;
}

SdrValue StreamReader::clearSdrOperand(SdrType type, const std::vector<ClearToken> &tokens,
    std::size_t &position, char outerQuote, std::size_t depth) const
{
    clearPointSeparator(tokens, position);
    if (position == tokens.size())
        fail(ReadErrorKind::Malformed, "Missing clear-text SDR operand");
    if (type == SdrType::DirectColor)
        return clearDirectColor(tokens, position);
    const ClearToken &token = tokens[position++];
    const auto boundedInteger = [this, &token](std::int64_t minimum, std::int64_t maximum) {
        const std::int64_t value = clearInteger(token);
        if (value < minimum || value > maximum)
            fail(ReadErrorKind::Malformed, "SDR integer exceeds its precision");
        return value;
    };
    switch (type)
    {
    case SdrType::Record:
        if (token.kind != ClearKind::String || token.quote == outerQuote)
            fail(ReadErrorKind::Malformed, "Nested SDR requires an alternating quote");
        return std::make_shared<const StructuredDataRecord>(clearSdr(token.text, token.quote, depth + 1));
    case SdrType::ColorIndex: return clearColorIndex(token);
    case SdrType::Name: return clearName(token);
    case SdrType::Enumeration:
        if (token.kind != ClearKind::Word || token.text.empty())
            fail(ReadErrorKind::Malformed, "Invalid clear-text SDR enumeration");
        return token.text;
    case SdrType::Integer:
    case SdrType::Index: return clearInteger(token);
    case SdrType::Integer8: return boundedInteger(-128, 127);
    case SdrType::Integer16: return boundedInteger(-32768, 32767);
    case SdrType::Integer32: return boundedInteger(INT32_MIN, INT32_MAX);
    case SdrType::Real: return RealOperand{clearGeneralReal(token)};
    case SdrType::String:
    case SdrType::FixedString:
        if (token.kind != ClearKind::String)
            fail(ReadErrorKind::Malformed, "Missing quoted SDR string");
        return token.text;
    case SdrType::ViewportCoordinate:
        if (m_picture.viewportMode == DeviceViewportMode::Fraction)
            return RealOperand{clearGeneralReal(token)};
        return clearInteger(token);
    case SdrType::Vdc:
        if (m_vdcType == VdcType::Real)
            return clearRealVdcCoordinate(token);
        return clearVdcCoordinate(token);
    case SdrType::ColorComponent: return static_cast<std::uint64_t>(clearUnsignedColor(token, m_colorComponentLimit));
    case SdrType::Unsigned8: return static_cast<std::uint64_t>(boundedInteger(0, UINT8_MAX));
    case SdrType::Unsigned16: return static_cast<std::uint64_t>(boundedInteger(0, UINT16_MAX));
    case SdrType::Unsigned32: return static_cast<std::uint64_t>(boundedInteger(0, UINT32_MAX));
    default: fail(ReadErrorKind::Unsupported, "SDR operand requires element-specific framing");
    }
}

std::uint32_t StreamReader::directoryLocation(const ClearToken &token, DirectoryLocationType type) const
{
    const std::int64_t value = clearInteger(token);
    if (value < 0 || static_cast<std::uint64_t>(value) > directoryLocationLimit(type))
        fail(ReadErrorKind::Malformed, "Picture directory location exceeds the selected type");
    return static_cast<std::uint32_t>(value);
}

ApplicationStructureDirectory StreamReader::clearApplicationDirectory(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const DirectoryLocationType type = static_cast<DirectoryLocationType>(
        clearEnumeration(clearOperand(parameters, position, false), {"UI8", "UI16", "UI32"}));
    ApplicationStructureDirectory directory{type, DirectoryLocationUnit::Characters, {}};
    do
    {
        clearPointSeparator(parameters, position);
        std::string identifier = clearQuotedOperand(parameters, position);
        const std::uint32_t offset = directoryLocation(clearOperand(parameters, position, true), type);
        directory.entries.push_back({std::move(identifier), offset});
    } while (position < parameters.size());
    return directory;
}

ApplicationStructureDirectory StreamReader::binaryApplicationDirectory(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const DirectoryLocationType type = static_cast<DirectoryLocationType>(binaryEnumeration(binaryInteger(data, position, 16), 2));
    const int width = directoryLocationWidth(type);
    ApplicationStructureDirectory directory{type, DirectoryLocationUnit::Octets, {}};
    do
    {
        std::string identifier = binaryString(data, position);
        const std::uint32_t offset = static_cast<std::uint32_t>(binaryBits(data, position, width));
        directory.entries.push_back({std::move(identifier), offset});
    } while (position < data.size());
    return directory;
}

PictureDirectory StreamReader::clearPictureDirectory(const std::vector<ClearToken> &parameters) const
{
    std::size_t position = 0;
    const DirectoryLocationType type = static_cast<DirectoryLocationType>(
        clearEnumeration(clearOperand(parameters, position, false), {"UI8", "UI16", "UI32"}));
    PictureDirectory result{type, DirectoryLocationUnit::Characters, {}};
    do
    {
        clearPointSeparator(parameters, position);
        std::string identifier = clearQuotedOperand(parameters, position);
        const std::uint32_t picture = directoryLocation(clearOperand(parameters, position, true), type);
        const std::uint32_t application = directoryLocation(clearOperand(parameters, position, true), type);
        result.entries.push_back({std::move(identifier), picture, application});
    } while (position < parameters.size());
    return result;
}

PictureDirectory StreamReader::binaryPictureDirectory(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    const DirectoryLocationType type = static_cast<DirectoryLocationType>(
        binaryEnumeration(binaryInteger(data, position, 16), 2));
    const int width = directoryLocationWidth(type);
    PictureDirectory result{type, DirectoryLocationUnit::Octets, {}};
    do
    {
        std::string identifier = binaryString(data, position);
        const std::uint32_t picture = static_cast<std::uint32_t>(binaryBits(data, position, width));
        const std::uint32_t application = static_cast<std::uint32_t>(binaryBits(data, position, width));
        result.entries.push_back({std::move(identifier), picture, application});
    } while (position < data.size());
    return result;
}

SymbolLibraries StreamReader::symbolLibraries(std::vector<std::string> names)
{
    if (names.empty())
        fail(ReadErrorKind::Malformed, "Expected a symbol library name");
    m_symbolLibraryCount = names.size();
    return {std::move(names)};
}

SymbolLibraries StreamReader::clearSymbolLibraries(const std::vector<ClearToken> &parameters)
{
    std::vector<std::string> names;
    std::size_t position = 0;
    while (position < parameters.size())
    {
        clearPointSeparator(parameters, position);
        names.push_back(clearQuotedOperand(parameters, position));
    }
    return symbolLibraries(std::move(names));
}

SymbolLibraries StreamReader::binarySymbolLibraries(const std::vector<std::uint8_t> &data)
{
    std::vector<std::string> names;
    std::size_t position = 0;
    while (position < data.size())
        names.push_back(binaryString(data, position));
    return symbolLibraries(std::move(names));
}

SymbolLibraryIndex StreamReader::symbolLibrary(std::int64_t index) const
{
    if (index <= 0 || static_cast<std::uint64_t>(index) > m_symbolLibraryCount)
        fail(ReadErrorKind::Malformed, "Symbol library index names no declared library");
    return {index};
}

SymbolSize StreamReader::symbolSize(SymbolScale scale, NumericOperand height, NumericOperand width) const
{
    if (!positiveVdc(height) || !positiveVdc(width))
        fail(ReadErrorKind::Malformed, "Symbol dimensions must be positive");
    return {scale, std::move(height), std::move(width)};
}

SymbolOrientation StreamReader::symbolOrientation(const std::array<VdcPoint, 2> &vectors) const
{
    if (!validSymbolOrientation(vectors[0], vectors[1]))
        fail(ReadErrorKind::Malformed, "Symbol orientation requires non-collinear vectors");
    return {vectors[0], vectors[1]};
}

Element StreamReader::clearSymbolAttribute(int id, const std::vector<ClearToken> &parameters) const
{
    if (id == SymbolLibIndex)
        return symbolLibrary(clearSingleInteger(parameters));
    if (id == SymbolOrientationId)
        return symbolOrientation(clearAttributePoints<2>(parameters, false));
    std::size_t position = 0;
    if (id == SymbolColorId)
    {
        const ColorValue value = clearColorOperand(parameters, position, clearPictureColorLimit());
        if (position != parameters.size())
            fail(ReadErrorKind::Malformed, "Unexpected symbol colour operands");
        return SymbolColor{value};
    }
    const SymbolScale scale = static_cast<SymbolScale>(
        clearEnumeration(clearOperand(parameters, position, false), {"HEIGHT", "WIDTH", "BOTH"}));
    const NumericOperand height = clearVdcOperand(clearOperand(parameters, position, true));
    const NumericOperand width = clearVdcOperand(clearOperand(parameters, position, true));
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected symbol size operands");
    return symbolSize(scale, height, width);
}

Element StreamReader::binarySymbolAttribute(int id, const std::vector<std::uint8_t> &data) const
{
    if (id == SymbolLibIndex)
        return symbolLibrary(binarySingleInteger(data, m_indexWidth));
    if (id == SymbolOrientationId)
        return symbolOrientation(binaryAttributePoints<2>(data));
    std::size_t position = 0;
    if (id == SymbolColorId)
    {
        const ColorValue value = binaryColorOperand(data, position);
        if (position != data.size())
            fail(ReadErrorKind::Malformed, "Unexpected symbol colour operands");
        return SymbolColor{value};
    }
    const SymbolScale scale = static_cast<SymbolScale>(binaryEnumeration(binaryInteger(data, position, 16), 2));
    const NumericOperand height = binaryVdcOperand(data, position);
    const NumericOperand width = binaryVdcOperand(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected symbol size operands");
    return symbolSize(scale, height, width);
}

FontProperties StreamReader::clearFontProperties(const std::vector<ClearToken> &parameters) const
{
    FontProperties result;
    std::size_t position = 0;
    do
    {
        const std::int64_t indicator = clearInteger(clearOperand(parameters, position, position != 0));
        const std::int64_t priority = clearInteger(clearOperand(parameters, position, true));
        clearPointSeparator(parameters, position);
        const std::string payload = clearQuotedOperand(parameters, position);
        FontProperty property{indicator, priority, clearSdr(payload, parameters[position - 1].quote, 0)};
        if (!validFontProperty(property, m_fontCount))
            fail(ReadErrorKind::Malformed, "Invalid font property or undefined font");
        result.values.push_back(std::move(property));
    } while (position < parameters.size());
    return result;
}

FontProperties StreamReader::binaryFontProperties(const std::vector<std::uint8_t> &data) const
{
    FontProperties result;
    std::size_t position = 0;
    do
    {
        const std::int64_t indicator = binaryInteger(data, position, m_indexWidth);
        const std::int64_t priority = binaryInteger(data, position, m_integerWidth);
        FontProperty property{indicator, priority, binarySdr(binaryString(data, position), 0)};
        if (!validFontProperty(property, m_fontCount))
            fail(ReadErrorKind::Malformed, "Invalid font property or undefined font");
        result.values.push_back(std::move(property));
    } while (position < data.size());
    return result;
}

void StreamReader::checkGlyphSource(std::int64_t source) const
{
    if (source <= 0)
        fail(ReadErrorKind::Malformed, "Invalid glyph source");
    if (source != 1)
        fail(ReadErrorKind::Unsupported, "Unrecognized registered glyph source");
}

std::size_t StreamReader::glyphCodeWidth(std::int64_t octets) const
{
    if (octets <= 0 || static_cast<std::uint64_t>(octets) > maxSdrBytes)
        fail(ReadErrorKind::Malformed, "Invalid glyph code width");
    return static_cast<std::size_t>(octets);
}

GlyphMapping StreamReader::acceptGlyphMapping(GlyphMapping mapping)
{
    if (!validGlyphMapping(mapping, m_characterSetCount))
        fail(ReadErrorKind::Malformed, "Invalid glyph mapping or character set index");
    m_glyphIndices.insert(mapping.characterSetIndex);
    return mapping;
}

std::vector<GlyphRun> StreamReader::clearGlyphAssociations(std::string_view payload, std::size_t octets) const
{
    const std::vector<ClearToken> tokens = tokenizeSdr(payload);
    std::size_t position = 0;
    const auto operand = [&]() -> const ClearToken & {
        return clearOperand(tokens, position, position != 0);
    };
    if (sdrType(clearInteger(operand())) != SdrType::Unsigned8)
        fail(ReadErrorKind::Malformed, "Invalid glyph code SDR member type");
    const std::int64_t count = clearInteger(operand());
    const std::size_t values = sdrCount(count, tokens.size() - position);
    if (values % 2 != 0 || values / 2 > maxSdrBytes / octets)
        fail(ReadErrorKind::Malformed, "Invalid glyph code SDR member count");
    std::vector<GlyphRun> runs;
    for (std::size_t i = 0; i < values / 2; ++i)
    {
        const std::uint32_t length = clearUnsignedColor(operand(), UINT8_MAX);
        const std::string &number = operand().text;
        std::vector<std::uint8_t> code;
        try
        {
            code = glyphCodeBytes(number, octets);
        }
        catch (const std::logic_error &)
        {
            fail(ReadErrorKind::Malformed, "Invalid glyph code value");
        }
        runs.push_back({static_cast<std::uint8_t>(length), std::move(code), 0});
    }
    if (sdrType(clearInteger(operand())) != SdrType::Unsigned32)
        fail(ReadErrorKind::Malformed, "Invalid glyph-name SDR member type");
    const std::int64_t nameCount = clearInteger(operand());
    if (nameCount != static_cast<std::int64_t>(runs.size()))
        fail(ReadErrorKind::Malformed, "Glyph name count does not match the run count");
    for (GlyphRun &run : runs)
        run.firstGlyph = clearUnsignedColor(operand(), UINT32_MAX);
    if (position != tokens.size())
        fail(ReadErrorKind::Malformed, "Unexpected glyph mapping operands");
    return runs;
}

std::vector<GlyphRun> StreamReader::binaryGlyphAssociations(const StructuredDataRecord &record, std::size_t octets) const
{
    if (record.members.size() != 2 || record.members[0].type != SdrType::Unsigned8 || record.members[1].type != SdrType::Unsigned32)
        fail(ReadErrorKind::Malformed, "Invalid glyph association SDR member types");
    const std::vector<SdrValue> &codes = record.members[0].values;
    const std::vector<SdrValue> &names = record.members[1].values;
    const std::size_t stride = octets + 1;
    if (codes.size() % stride != 0 || codes.size() / stride != names.size())
        fail(ReadErrorKind::Malformed, "Glyph name count does not match the run count");

    std::vector<GlyphRun> runs;
    std::size_t position = 0;
    for (const SdrValue &name : names)
    {
        GlyphRun run{static_cast<std::uint8_t>(std::get<std::uint64_t>(codes[position++])), {},
            static_cast<std::uint32_t>(std::get<std::uint64_t>(name))};
        for (std::size_t i = 0; i < octets; ++i)
            run.firstCode.push_back(static_cast<std::uint8_t>(std::get<std::uint64_t>(codes[position++])));
        runs.push_back(std::move(run));
    }
    return runs;
}

GlyphMapping StreamReader::clearGlyphMapping(const std::vector<ClearToken> &parameters)
{
    std::size_t position = 0;
    const auto operand = [&]() -> const ClearToken & {
        return clearOperand(parameters, position, position != 0);
    };
    const std::int64_t index = clearInteger(operand());
    const CharacterSetType type = static_cast<CharacterSetType>(clearEnumeration(operand(),
        {"STD94", "STD96", "STD94MULTIBYTE", "STD96MULTIBYTE", "COMPLETECODE"}));
    clearPointSeparator(parameters, position);
    std::string designation = clearQuotedOperand(parameters, position);
    const std::int64_t octets = clearInteger(operand());
    checkGlyphSource(clearInteger(operand()));
    clearPointSeparator(parameters, position);
    const std::string payload = clearQuotedOperand(parameters, position);
    if (position != parameters.size())
        fail(ReadErrorKind::Malformed, "Unexpected glyph mapping operands");
    return acceptGlyphMapping({index, {type, std::move(designation)}, octets,
        clearGlyphAssociations(payload, glyphCodeWidth(octets))});
}

GlyphMapping StreamReader::binaryGlyphMapping(const std::vector<std::uint8_t> &data)
{
    std::size_t position = 0;
    const std::int64_t index = binaryInteger(data, position, m_indexWidth);
    const CharacterSetType type = static_cast<CharacterSetType>(binaryEnumeration(binaryInteger(data, position, 16), 4));
    std::string designation = binaryString(data, position);
    const std::int64_t octets = binaryInteger(data, position, m_integerWidth);
    checkGlyphSource(binaryInteger(data, position, m_indexWidth));
    const StructuredDataRecord record = binarySdr(binaryString(data, position), 0);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected glyph mapping operands");
    return acceptGlyphMapping({index, {type, std::move(designation)}, octets,
        binaryGlyphAssociations(record, glyphCodeWidth(octets))});
}

std::string StreamReader::binaryString(const std::vector<std::uint8_t> &data) const
{
    std::size_t position = 0;
    std::string value = binaryString(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected data after binary string");
    return value;
}

std::string StreamReader::binaryString(const std::vector<std::uint8_t> &data, std::size_t &position) const
{
    if (position == data.size())
        fail(ReadErrorKind::Malformed, "Missing binary string length");

    unsigned int count = data[position++];
    std::string value;
    bool continued = count == 255;
    do
    {
        if (continued)
        {
            if (data.size() - position < 2)
                fail(ReadErrorKind::Malformed, "Incomplete binary string count");
            count = (static_cast<unsigned int>(data[position]) << 8) | data[position + 1];
            position += 2;
            continued = (count & 32768) != 0;
            count &= 32767;
        }
        if (count > data.size() - position)
            fail(ReadErrorKind::Malformed, "Incomplete binary string data");
        value.append(reinterpret_cast<const char *>(data.data() + position), count);
        position += count;
    } while (continued);
    return value;
}

TextElement StreamReader::binaryText(const std::vector<std::uint8_t> &data)
{
    std::size_t position = 0;
    const VdcPoint point = binaryVdcPoint(data, position);
    AppendText piece = binaryTextPiece(data, position);
    return {point, piece.flag, std::move(piece.text)};
}

RestrictedText StreamReader::binaryRestrictedText(const std::vector<std::uint8_t> &data)
{
    std::size_t position = 0;
    const NumericOperand width = binaryVdcOperand(data, position);
    const NumericOperand height = binaryVdcOperand(data, position);
    validateTextExtents(width, height);
    const VdcPoint point = binaryVdcPoint(data, position);
    AppendText piece = binaryTextPiece(data, position);
    return {width, height, point, piece.flag, std::move(piece.text)};
}

AppendText StreamReader::binaryTextPiece(const std::vector<std::uint8_t> &data, std::size_t position)
{
    const TextFlag flag = static_cast<TextFlag>(binaryEnumeration(binaryInteger(data, position, 16), 1));
    std::string text = binaryString(data, position);
    if (position != data.size())
        fail(ReadErrorKind::Malformed, "Unexpected data after text string");
    if (flag == TextFlag::Final && !m_applications.finalAppendAllowed())
        fail(ReadErrorKind::Malformed, "An application structure substring must leave text open");
    m_textOpen = flag == TextFlag::NotFinal;
    return {flag, std::move(text)};
}

void StreamReader::enterDefaults()
{
    m_inDefaults = true;
    m_picture = m_defaultPicture;
}

MetafileDefaultsReplacement StreamReader::finishDefaults(std::shared_ptr<MetafileDefaultElements> payload)
{
    if (payload->elements.empty())
        fail(ReadErrorKind::Malformed, "Empty metafile defaults scope");
    m_defaultPicture = m_picture;
    m_inDefaults = false;
    return {std::move(payload)};
}

MetafileDefaultsReplacement StreamReader::clearDefaults(const std::vector<ClearToken> &parameters)
{
    if (!parameters.empty())
        fail(ReadErrorKind::Malformed, "Unexpected BEGIN METAFILE DEFAULTS parameters");
    enterDefaults();
    std::shared_ptr<MetafileDefaultElements> payload = std::make_shared<MetafileDefaultElements>();
    while (std::optional<Element> element = nextClear())
    {
        if (payload->elements.size() == m_limits.defaultElements)
            fail(ReadErrorKind::LimitExceeded, "Metafile defaults exceed the element limit");
        payload->elements.push_back(std::move(*element));
    }
    return finishDefaults(std::move(payload));
}

MetafileDefaultsReplacement StreamReader::binaryDefaults(const std::vector<std::uint8_t> &data,
    const std::vector<PayloadLocation> &locations)
{
    const ReadLocation outerLocation = m_location;
    const std::optional<ElementId> outerElement = m_element;
    std::istringstream nested(std::string(data.begin(), data.end()), std::ios::binary);
    std::istream *const outerStream = m_stream;
    std::shared_ptr<MetafileDefaultElements> payload = std::make_shared<MetafileDefaultElements>();
    enterDefaults();
    m_stream = &nested;
    m_location = {};
    try
    {
        while (nested.rdbuf()->in_avail() > 0)
        {
            if (payload->elements.size() == m_limits.defaultElements)
                fail(ReadErrorKind::LimitExceeded, "Metafile defaults exceed the element limit");
            payload->elements.push_back(nextBinary());
        }
    }
    catch (const ReadError &error)
    {
        m_stream = outerStream;
        m_location = outerLocation;
        m_element = outerElement;
        const auto part = std::upper_bound(locations.begin(), locations.end(), error.location.offset,
            [](std::size_t offset, const PayloadLocation &where) { return offset < where.payloadOffset; });
        const PayloadLocation &where = *std::prev(part);
        const ReadLocation location{where.streamOffset + error.location.offset - where.payloadOffset, 0, 0};
        throw ReadError(error.kind, location, error.element ? error.element : outerElement, error.what());
    }
    catch (...)
    {
        m_stream = outerStream;
        m_location = outerLocation;
        m_element = outerElement;
        throw;
    }
    m_stream = outerStream;
    m_location = outerLocation;
    m_element = outerElement;
    return finishDefaults(std::move(payload));
}

std::optional<Element> StreamReader::next()
{
    if (m_failure)
        std::rethrow_exception(m_failure);
    if (m_phase == Phase::Complete)
        return std::nullopt;

    try
    {
        std::optional<Element> event = m_encoding == Encoding::Binary
            ? std::optional<Element>{nextBinary()} : nextClear();
        if (event && m_element)
        {
            m_applications.advance(m_element->elementClass, m_element->elementId);
            m_segments.advance(m_element->elementClass, m_element->elementId);
            if (isTileElement(m_element->elementClass, m_element->elementId))
                --m_tilesRemaining;
        }
        return event;
    }
    catch (const ReadError &)
    {
        m_failure = std::current_exception();
        throw;
    }
}

Element StreamReader::nextBinary()
{
    m_element.reset();
    const unsigned int header = binaryWord();
    m_element = ElementId{static_cast<int>(header >> 12), static_cast<int>((header >> 5) & 127)};
    unsigned int partition = header & 31;
    if (partition == 31)
        partition = binaryWord();
    std::vector<std::uint8_t> data;
    std::vector<PayloadLocation> locations;
    const bool defaults = m_element->elementClass == 1 && m_element->elementId == MfDefRep;
    std::size_t partitions = 0;
    for (;;)
    {
        if (partitions == m_limits.binaryPartitions)
            fail(ReadErrorKind::LimitExceeded, "Binary element exceeds the partition limit");
        ++partitions;
        const unsigned int length = partition & 32767;
        if (length > m_limits.elementBytes - data.size())
            fail(ReadErrorKind::LimitExceeded, "Binary element exceeds the byte limit");
        if (defaults)
            locations.push_back({data.size(), m_location.offset});
        for (unsigned int i = 0; i < length; ++i)
            data.push_back(static_cast<std::uint8_t>(octet()));
        if ((partition & 32768) == 0)
            break;
        partition = binaryWord();
    }
    if (data.size() % 2 != 0 && octet() != 0)
        fail(ReadErrorKind::Malformed, "Nonzero CGM alignment octet");

    validatePlacement();
    const int id = m_element->elementId;
    if (m_element->elementClass == 0)
    {
        switch (id)
        {
        case No_Op:
            return NoOp{std::move(data)};
        case B_Mf:
            return beginMetafile(binaryString(data));
        case E_Mf:
            return endMetafile(!data.empty());
        case B_ProtRegion:
            return beginProtectionRegion(binarySingleInteger(data, m_indexWidth));
        case B_Application: return binaryApplication(data);
        case B_ApplicationBody: return beginApplicationBody(!data.empty());
        case E_Application: return endApplication(!data.empty());
        case B_TileArray: return binaryTileArray(data);
        case E_TileArray: return endTileArray(!data.empty());
        case E_ProtRegion:
            return endProtectionRegion(!data.empty());
        case B_Seg:
            return beginSegment(binarySingleInteger(data, m_namePrecision));
        case E_Seg:
            return endSegment(!data.empty());
        case B_Pic:
            return beginPicture(binaryString(data));
        case B_Pic_Body:
            return beginPictureBody(!data.empty());
        case E_Pic:
            return endPicture(!data.empty());
        }
    }
    if (m_element->elementClass == 1)
    {
        switch (id)
        {
        case MfVersion:
            return metafileVersion(binarySingleInteger(data, m_integerWidth));
        case MfDescrip:
            return MetafileDescription{binaryString(data)};
        case vdcType:
            return binaryVdcType(data);
        case IntPrec:
        {
            const BinaryIntegerPrecision precision = binaryIntegerPrecision(data);
            m_integerWidth = precision.width;
            return IntegerPrecision{precision};
        }
        case IndexPrec:
        {
            const BinaryIntegerPrecision precision = binaryIntegerPrecision(data);
            m_indexWidth = precision.width;
            return IndexPrecision{precision};
        }
        case RealPrec:
        {
            const BinaryRealPrecision precision = binaryRealPrecision(data);
            m_generalRealPrecision = precision;
            if (precision.representation == RealPrecision::Floating)
                m_scalingWidth = precision.exponentOrWholeWidth + precision.fractionWidth;
            return GeneralRealPrecision{precision};
        }
        case MfElList:
            return metafileElementList(binaryElementList(data));
        case NamePrec:
        {
            const BinaryIntegerPrecision precision = binaryIntegerPrecision(data);
            m_namePrecision = precision.width;
            return NamePrecision{precision};
        }
        case SegPriExt:
        {
            std::size_t position = 0;
            const std::int64_t minimum = binaryInteger(data, position, m_integerWidth);
            const std::int64_t maximum = binaryInteger(data, position, m_integerWidth);
            if (position != data.size())
                fail(ReadErrorKind::Malformed, "Unexpected segment priority extent operands");
            return segmentPriorityExtent(minimum, maximum);
        }
        case MfDefRep:
            return binaryDefaults(data, locations);
        case FontList:
            return binaryFontList(data);
        case CharList:
            return binaryCharacterSetList(data);
        case CharAnnounce:
            return static_cast<CharCodeAnnouncer>(binaryEnumeration(binarySingleInteger(data, 16), 3));
        }
    }
    if (m_element->elementClass == 1 && id == MaxVdcExt)
        return MaximumVdcExtent{rectangle(binaryPointList(data, 2))};
    if (m_element->elementClass == 2 && id == ApplicationDirectoryId)
        return binaryApplicationDirectory(data);
    if (m_element->elementClass == 1 && id == PictureDirectoryId)
        return binaryPictureDirectory(data);
    if (m_element->elementClass == 1 && id == SymbolLibraryListId)
        return binarySymbolLibraries(data);
    if (m_element->elementClass == 5 && id >= SymbolLibIndex && id <= SymbolOrientationId)
        return binarySymbolAttribute(id, data);
    if (m_element->elementClass == 9 && id == ApplicationAttributeId)
        return binaryApplicationAttribute(data);
    if (m_element->elementClass == 1 && id == FontPropertiesId)
        return binaryFontProperties(data);
    if (m_element->elementClass == 1 && id == GlyphMappingId)
        return binaryGlyphMapping(data);
    if (m_element->elementClass == 1 && id == ColorCalibrationId)
        return binaryColorCalibration(data);
    if (m_element->elementClass == 1 && isColorDescriptor(id))
        return binaryColorDescriptor(id, data);
    if (m_element->elementClass == 2 && id == ColSelMode)
        return binaryColorMode(data);
    if (m_element->elementClass == 2 && id == BackCol)
        return binaryBackgroundColor(data);
    if (m_element->elementClass == 2)
    {
        if (const std::optional<SizeAttribute> attribute = bundleSizeAttribute(id))
            return binaryBundle(*attribute, data);
        if (id == TRep || id == FRep)
            return binaryTextOrFillBundle(id, data);
    }
    if (m_element->elementClass == 2 && id == HatchStyleDef)
        return binaryHatchDefinition(data);
    if (m_element->elementClass == 2 && id == GeoPatternDef)
        return binaryGeometricPattern(data);
    if (m_element->elementClass == 2 && id == LineEdgeTypeDef)
        return binaryLineDefinition(data);
    if (m_element->elementClass == 2 && id == DevVP)
        return binaryViewport(data);
    if (m_element->elementClass == 2 && id == DevVPMode)
        return binaryViewportMode(data);
    if (m_element->elementClass == 2 && id == DevVPMap)
        return binaryViewportMapping(data);
    if (m_element->elementClass == 2 && id == ScalMode)
        return binaryScaling(data);
    if (m_element->elementClass == 2 && isSizeSpecificationModeElement(id))
    {
        const std::int64_t mode = binarySingleInteger(data, 16);
        if (mode < 0 || mode > 3)
            fail(ReadErrorKind::Malformed, "Invalid binary size specification mode");
        return setSizeMode(id, static_cast<SpecificationMode>(mode));
    }
    if (m_element->elementClass == 5)
    {
        if (const std::optional<BundleKind> kind = bundleKind(id))
            return BundleIndex{*kind, attributeIndex(binarySingleInteger(data, m_indexWidth), true)};
        if (const std::optional<TypeAttributeKind> kind = typeAttributeKind(id))
            return TypeAttribute{*kind, attributeIndex(binarySingleInteger(data, m_indexWidth), false)};
        if (id == EdVis)
            return EdgeVisibility{binaryEnumeration(binarySingleInteger(data, 16), 1) != 0};
        if (id == InterpInterior)
            return binaryInterpolation(data);
        if (id == IntStyle)
            return static_cast<InteriorStyle>(binaryEnumeration(binarySingleInteger(data, 16), maximumInteriorStyle(m_metafileVersion)));
        if (id == HatchIndex)
            return HatchIndexAttribute{attributeIndex(binarySingleInteger(data, m_indexWidth), false)};
        if (id == PatIndex)
            return PatternIndexAttribute{attributeIndex(binarySingleInteger(data, m_indexWidth), true)};
        if (id == TPrec)
            return static_cast<TextPrecision>(binaryEnumeration(binarySingleInteger(data, 16), 2));
        if (id == TPath)
            return static_cast<TextPath>(binaryEnumeration(binarySingleInteger(data, 16), 3));
        if (id == TextScore)
            return binaryTextScore(data);
        if (id == RestrictedTextTypeId)
            return RestrictedTextType{attributeIndex(binarySingleInteger(data, m_indexWidth), true)};
        if (isAdvancedStrokeAttribute(id))
            return binaryStroke(id, data);
        if (id == CExpFac || id == CSpace)
            return textRealAttribute(id, binaryGeneralReal(data));
        if (id == TAlign)
            return binaryTextAlignment(data);
        if (id == TFIndex)
            return TextFontIndex{attributeIndex(binarySingleInteger(data, m_indexWidth), true)};
        if (id == CSetIndex || id == AltCSetIndex)
            return CharacterSetIndex{attributeIndex(binarySingleInteger(data, m_indexWidth), true), id == AltCSetIndex};
        if (id == AspsFlags)
            return binaryAspectSourceFlags(data);
        if (id == CHeight)
            return binaryCharacterHeight(data);
        if (id == PickId)
            return pickIdentifier(binarySingleInteger(data, m_namePrecision));
        if (id == COrient)
            return binaryCharacterOrientation(data);
        if (const std::optional<SizeAttribute> attribute = sizeAttribute(id))
            return binarySize(*attribute, data);
        if (const std::optional<ColorAttributeKind> kind = colorAttributeKind(id))
            return binaryColorAttribute(*kind, data);
        if (id == ColTab)
            return binaryColorTable(data);
        if (id == FillRef)
            return FillReferencePoint{binaryAttributePoints<1>(data)[0]};
        if (id == PatSize)
        {
            const SpecificationMode mode = m_picture.sizeModes[static_cast<std::size_t>(SizeAttribute::Interior)];
            if (mode != SpecificationMode::Absolute)
            {
                std::size_t position = 0;
                const auto real = [&] { return binaryReal(data, position, m_generalRealPrecision); };
                const RealVdcPoint height{real(), real()};
                const RealVdcPoint width{real(), real()};
                if (position != data.size())
                    fail(ReadErrorKind::Malformed, "Unexpected pattern vector operands");
                return PatternSize{height, width, mode};
            }
            const std::array<VdcPoint, 2> vectors = binaryAttributePoints<2>(data);
            return PatternSize{vectors[0], vectors[1]};
        }
        if (id == PatTab)
            return binaryPatternTable(data);
    }
    if (m_element->elementClass == 2 && id == vdcExtent)
        return pictureExtent(rectangle(binaryPointList(data, 2)));
    if (m_element->elementClass == 3)
    {
        if (id == ClipRect)
            return pictureClipRectangle(rectangle(binaryPointList(data, 2)));
        if (id == SavePrimCtx || id == RestorePrimCtx)
            return primitiveContext(id, binarySingleInteger(data, m_namePrecision));
        if (id == MitreLimitId)
            return strokeReal(id, binaryGeneralReal(data));
        if (id == GenTextMode)
            return GeneralizedTextPath{static_cast<GeneralizedTextPathMode>(binaryEnumeration(binarySingleInteger(data, 16), 2))};
        if (id == ProtRegion)
        {
            std::size_t position = 0;
            const std::int64_t index = binaryInteger(data, position, m_indexWidth);
            const std::int64_t mode = binaryInteger(data, position, m_indexWidth);
            if (position != data.size())
                fail(ReadErrorKind::Malformed, "Unexpected protection region operands");
            return protectionRegion(index, mode);
        }
        if (id == AuxCol || id == Transp || id == TranspCellColor)
            return binaryTransparencyControl(id, data);
        if (id == ClipIndic)
            return binaryClipIndicator(data);
        if (id >= LineClipMode && id <= EdgeClipMode)
            return setClippingMode(id, static_cast<ClippingMode>(binaryEnumeration(binarySingleInteger(data, 16), 2)));
        if (id == vdcIntPrec)
            return binaryVdcIntegerPrecision(data);
        if (id == vdcRPrec)
        {
            m_picture.realPrecision = binaryRealPrecision(data);
            return VdcRealPrecision{m_picture.realPrecision};
        }
    }
    if (m_element->elementClass == 4 && id == Cell_Array)
        return binaryCellArray(data);
    if ((m_element->elementClass == 6 && id == C_Escape)
        || (m_element->elementClass == 7 && (id == Message || id == Ap_Data)))
        return binaryExternal(m_element->elementClass, id, data);
    if (m_element->elementClass == 4 && id == Gen_D_Prim)
        return binaryGdp(data);
    if ((m_element->elementClass == 0 && (id == B_Figure || id == E_Figure))
        || (m_element->elementClass == 3 && id == ::NewRegion)
        || (m_element->elementClass == 4 && id == ::ConnectingEdge))
        return figureElement(!data.empty());
    if (m_element->elementClass == 0 && id >= B_CompoundLine && id <= E_CompoundTextPath)
        return compoundElement(!data.empty());
    if (m_element->elementClass == 8 && id >= CopySeg && id <= ClipInh)
        return binarySegmentControl(id, data);
    if (m_element->elementClass == 8 && id >= SegTran && id <= SegPickPri)
        return binarySegmentAttribute(id, data);
    if (m_element->elementClass == 4 && id == Text)
        return binaryText(data);
    if (m_element->elementClass == 4 && id == Rex_Text)
        return binaryRestrictedText(data);
    if (m_element->elementClass == 4 && id == App_Text)
        return binaryTextPiece(data, 0);
    if (m_element->elementClass == 4 && id == C_Rectangle)
        return Rectangle{rectangle(binaryPointList(data, 2))};
    if (m_element->elementClass == 4 && id == PolySymbolId)
    {
        std::size_t position = 0;
        const std::int64_t index = attributeIndex(binaryInteger(data, position, m_indexWidth), true);
        return PolySymbol{index, binaryPointList(data, 1, position, data.size())};
    }
    if (isTileElement(m_element->elementClass, id))
        return binaryTile(id, data);
    if (m_element->elementClass == 4 && (id == NubId || id == NurbId))
        return binarySpline(id, data);
    if (m_element->elementClass == 4 && id == PolyBezierId)
        return binaryBezier(data);
    if (m_element->elementClass == 4 && isArc(id))
        return binaryArc(id, data);
    if (m_element->elementClass == 4 && id == Cgm_Circle)
        return binaryCircle(data);
    if (m_element->elementClass == 4 && id == C_Ellipse)
        return ellipse(binaryAttributePoints<3>(data));
    if (m_element->elementClass == 4 && id == Poly_Set)
        return binaryPolygonSet(data);
    if (m_element->elementClass == 4 && (id == PolyLine || id == Dis_Poly || id == PolyMarker || id == C_Polygon))
        return pointPrimitive(id, binaryPointList(data, minimumPrimitivePoints(id)));
    fail(ReadErrorKind::Unsupported, "Unsupported CGM command");
}

}

std::unique_ptr<MetafileReader> createReader(std::istream &stream, Iso2022ClearText coding)
{
    return createReader(stream, coding, {});
}

std::unique_ptr<MetafileReader> createReader(std::istream &stream, Iso2022ClearText coding, const ReadLimits &limits)
{
    validateIso2022FinalByte(coding.finalByte);
    return std::make_unique<StreamReader>(stream, Encoding::ClearText, coding.finalByte, limits);
}

std::unique_ptr<MetafileReader> createReader(std::istream &stream, Encoding encoding)
{
    return createReader(stream, encoding, {});
}

std::unique_ptr<MetafileReader> createReader(std::istream &stream, Encoding encoding, const ReadLimits &limits)
{
    if (encoding != Encoding::Binary && encoding != Encoding::ClearText)
        throw ReadError(ReadErrorKind::Unsupported, {}, {}, "Unsupported CGM input encoding");
    return std::make_unique<StreamReader>(stream, encoding, std::nullopt, limits);
}

}
