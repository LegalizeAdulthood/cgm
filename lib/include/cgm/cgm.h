#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace cgm
{

enum class Encoding
{
    Binary = 7,
    ClearText = 8,
    Character = 9
};

// Supply the ISO 2375 designation final byte for the selected clear-text repertoire.
struct Iso2022ClearText { std::uint8_t finalByte; };

enum class VdcType
{
    Integer = 0,
    Real
};

enum class CharCodeAnnouncer
{
    Basic7Bit = 0,
    Basic8Bit,
    Extended7Bit,
    Extended8Bit
};

enum class CharacterSetType
{
    Standard94, Standard96, Standard94Multibyte, Standard96Multibyte, CompleteCode
};

struct CharacterSetDesignator
{
    CharacterSetType type;
    std::string designation;
};

enum class DeviceViewportMode { Fraction, Millimetres, PhysicalDeviceCoordinates };
enum class ViewportHorizontalAlignment { Left, Center, Right };
enum class ViewportVerticalAlignment { Bottom, Center, Top };

enum class ScalingMode
{
    Abstract,
    Metric
};

enum class ColorMode
{
    Indexed,
    Direct
};

enum class SpecificationMode
{
    Absolute,
    Scaled,
    Fractional,
    Millimetres
};

enum class GeneralizedTextPathMode { Off, NonTangential, AxisTangential };

enum class ProtectionRegionMode { Off = 1, Clip, Shield };

enum class ClippingMode { Locus, Shape, LocusThenShape };

enum class MessageAction { NoAction, Action };

enum class TextFlag
{
    NotFinal,
    Final
};

enum class TextPrecision
{
    String,
    Character,
    Stroke
};

enum class TextPath
{
    Right,
    Left,
    Up,
    Down
};

enum class HorizAlign
{
    Normal,
    Left,
    Center,
    Right,
    Continuous
};

enum class VertAlign
{
    Normal,
    Top,
    Cap,
    Half,
    Base,
    Bottom,
    Continuous
};

enum class InteriorStyle
{
    Hollow,
    Solid,
    Pattern,
    Hatch,
    Empty,
    GeometricPattern,
    Interpolated
};

enum class HatchStyle { Parallel, Crosshatch };
struct TextScoreFlag { int type; bool enabled; };
enum class InterpolationStyle { Parallel = 1, Elliptical, Triangular };

enum class Aspect
{
    LineType, LineWidth, LineColor, MarkerType, MarkerSize, MarkerColor,
    TextFontIndex, TextPrecision, CharacterExpansion, CharacterSpacing, TextColor,
    InteriorStyle, FillColor, HatchIndex, PatternIndex, EdgeType, EdgeWidth, EdgeColor
};

enum class AspectSource { Individual, Bundled };

struct AspectSourceFlag
{
    Aspect aspect;
    AspectSource source;
};

enum class RealPrecision
{
    Floating,
    Fixed
};

// An exact fixed-point value is whole plus fraction / 2^32.
struct FixedPointReal
{
    std::int32_t whole;
    std::uint32_t fraction;
};

using RealOperand = std::variant<double, FixedPointReal>;
using NumericOperand = std::variant<std::int64_t, double, FixedPointReal>;
enum class SymbolScale { Height, Width, Both };
using BundleSize = std::variant<int, double, FixedPointReal>;

// A binary real operand supplied with full double precision.
struct FloatingPointReal
{
    double value;
};

struct ElementId
{
    int elementClass;
    int elementId;
};

enum class MetafileElementSet
{
    Drawing = 0,
    DrawingPlusControl = 1,
    Version2 = 2,
    ExtendedPrimitives = 3,
    Version2Gksm = 4,
    Version3 = 5,
    Version4 = 6
};

using MetafileElementEntry = std::variant<ElementId, MetafileElementSet>;

// Predefined line types.
enum LineType
{
    LT_Solid = 1,
    LT_Dash = 2,
    LT_Dot = 3,
    LT_DashDot = 4,
    LT_DashDotDot = 5
};

// Predefined marker types.
enum MarkerType
{
    MT_Dot = 1,
    MT_Plus = 2,
    MT_Asterisk = 3,
    MT_Circle = 4,
    MT_Cross = 5
};

// Predefined hatch types.
enum HatchType
{
    HT_HorizontalLines = 1,
    HT_VerticalLines = 2,
    HT_PositiveSlopeLines = 3,
    HT_NegativeSlopeLines = 4,
    HT_HorizontalVerticalCrossHatch = 5,
    HT_PositiveNegativeSlopeCrossHatch = 6
};

template <typename T>
struct Point
{
    T x;
    T y;
};

using RealVdcCoordinate = std::variant<double, FixedPointReal>;
using RealVdcPoint = Point<RealVdcCoordinate>;
using VdcPoint = std::variant<Point<std::int64_t>, RealVdcPoint>;

struct SegmentTransform
{
    std::array<RealOperand, 4> linear; // a11, a12, a21, a22
    VdcPoint translation;            // a13, a23
};

enum class InheritanceSelector
{
    LineIndex, Linetype, LineWidth, LineColr, LineClipMode, MarkerIndex,
    MarkerType, MarkerSize, MarkerColr, MarkerClipMode, TextIndex, TextFontIndex,
    TextPrec, CharExpan, CharSpace, TextColr, CharHeight, CharOri,
    TextPath, TextAlign, FillIndex, IntStyle, FillColr, HatchIndex,
    PatIndex, EdgeIndex, EdgeType, EdgeWidth, EdgeColr, EdgeVis,
    EdgeClipMode, FillRefPt, PatSize, AuxColr, Transparency, LineAttr,
    MarkerAttr, TexPresAndPlacemAttr, TextPlacemAndOriAttr, FillAttr, EdgeAttr, PatAttr,
    OutputCtrl, PickId, AllAttrCtrl, AllInh, LinetypeAsf, LineWidthAsf,
    LineColrAsf, MarkerTypeAsf, MarkerSizeAsf, MarkerColrAsf, TextFontIndexAsf, TextPrecAsf,
    CharExpanAsf, CharSpaceAsf, TextColrAsf, IntStyleAsf, FillColrAsf, HatchIndexAsf,
    PatIndexAsf, EdgeTypeAsf, EdgeWidthAsf, EdgeColrAsf, AllLine, AllMarker,
    AllText, AllFill, AllEdge, All, MitreLimit, LineCap,
    LineJoin, LineTypeCont, LineTypeInitOffset, TextScoreType, RestrTextType, InterpolatedInterior,
    EdgeCap, EdgeJoin, EdgeTypeCont, EdgeTypeInitOffset, SymbolLibIndex, SymbolColr,
    SymbolSize, SymbolOri, SymbolAttr
};
enum class InheritanceSource { StateList, Segment };
enum class ClipInheritance { StateList, Intersection };

using RealViewportPoint = Point<std::variant<double, FixedPointReal>>;

template<typename Entry>
struct IncrementalList
{
    Entry first;
    std::vector<Entry> deltas;
};

enum class ArcClosure { Pie, Chord };

enum class PolygonEdge { Invisible, Visible, CloseInvisible, CloseVisible };

template<typename Coordinate>
struct PolygonVertex
{
    Point<Coordinate> point;
    PolygonEdge edge;
};

struct ColorIndex
{
    std::uint32_t value;
};

enum class ColorModel { RGB = 1, CIELAB, CIELUV, CMYK, RGBRelated };

struct ColorScaleOffset
{
    RealOperand scale;
    RealOperand offset;
};

struct DirectColor
{
    std::uint32_t red;
    std::uint32_t green;
    std::uint32_t blue;
    // For CMYK the first three components are C, M, Y and this is K.
    std::optional<std::uint32_t> black = std::nullopt;
};

using ColorValue = std::variant<ColorIndex, DirectColor>;

struct ColorGrid
{
    int columns;
    int rows;
    // Zero inherits. Binary uses a bit width. Clear text uses a maximum value.
    std::uint32_t localPrecision;
    std::vector<ColorValue> cells;
};

struct ColorRowGrid
{
    int columns;
    int rows;
    std::uint32_t localPrecision;
    // A short row repeats its final colour to fill the declared width.
    std::vector<std::vector<ColorValue>> rowCells;
};

struct ColorRun
{
    int count;
    ColorValue color;
};

struct ColorRunGrid
{
    int columns;
    int rows;
    std::uint32_t localPrecision;
    std::vector<std::vector<ColorRun>> runs;
};

struct Color
{
    float red;
    float green;
    float blue;
};

enum class SdrType
{
    Record = 1, ColorIndex, DirectColor, Name, Enumeration, Integer,
    Integer8 = 8, Integer16, Integer32, Index, Real, String, FixedString,
    ViewportCoordinate, Vdc, ColorComponent, Unsigned8, Unsigned32,
    Bitstream, ColorList, Unsigned16
};

struct StructuredDataRecord;
using SdrValue = std::variant<std::int64_t, std::uint64_t, RealOperand, std::string,
    ColorIndex, DirectColor, std::shared_ptr<const StructuredDataRecord>>;

struct SdrMember
{
    SdrType type;
    std::vector<SdrValue> values;
};

struct StructuredDataRecord
{
    std::vector<SdrMember> members;
};

enum class ColorCalibrationSelection
{
    Unspecified = 1, ReferenceWhite, WhiteAndMatrix1, WhiteMatrix1AndLookup,
    WhiteMatricesAndLookup, WhiteAndMatrices, LookupAndMatrix2, Matrix2, WhiteAndGrid
};

struct ColorCalibration
{
    ColorCalibrationSelection selection = ColorCalibrationSelection::Unspecified;
    std::array<RealOperand, 3> referenceWhite{};
    std::array<RealOperand, 9> matrix1{};
    std::array<RealOperand, 9> matrix2{};
    std::array<std::vector<std::array<std::uint32_t, 2>>, 3> lookupTables;
    std::vector<DirectColor> gridLocations;
    std::vector<std::array<RealOperand, 3>> gridValues;
};

struct FontProperty
{
    std::int64_t indicator;
    std::int64_t priority;
    StructuredDataRecord value;
};

struct GlyphRun
{
    std::uint8_t count;
    std::vector<std::uint8_t> firstCode;
    std::uint32_t firstGlyph;
};

struct GlyphMapping
{
    std::int64_t characterSetIndex;
    CharacterSetDesignator basisSet;
    std::int64_t octetsPerCode;
    std::vector<GlyphRun> runs;
};

enum class DirectoryLocationType { Unsigned8, Unsigned16, Unsigned32 };

struct ApplicationDirectoryEntry
{
    std::string identifier;
    std::uint32_t location;
};

struct PictureDirectoryEntry
{
    std::string identifier;
    std::uint32_t pictureLocation;
    std::uint32_t applicationStructureDirectoryLocation;
};

struct SplineCurve
{
    int order;
    std::vector<VdcPoint> controlPoints;
    std::vector<RealOperand> knots;
    RealOperand start;
    RealOperand end;
};

enum class BezierContinuity { Discontinuous = 1, Continuous };

enum class TilePathDirection { Degrees0, Degrees90, Degrees180, Degrees270 };
enum class TileLineDirection { Degrees90, Degrees270 };

struct TileArrayAxis
{
    std::int64_t tiles;
    std::int64_t cellsPerTile;
    RealOperand cellSize;
    std::int64_t imageOffset;
    std::int64_t imageCells;
};

struct TileArrayDefinition
{
    VdcPoint position;
    TilePathDirection pathDirection;
    TileLineDirection lineDirection;
    TileArrayAxis path;
    TileArrayAxis line;
};

enum class TileCompression { NullBackground, NullForeground, T6, T4OneDimensional, T4TwoDimensional, Bitmap, RunLength };

struct TileBitstream
{
    // Most significant bit first. Low unused bits in the final byte are zero.
    std::vector<std::uint8_t> bytes;
    std::size_t bitCount;
};

struct TilePayload
{
    TileCompression compression;
    std::int64_t rowPadding;
    StructuredDataRecord parameters;
    TileBitstream cells;
};

struct BitonalTile
{
    TilePayload payload;
    ColorValue background;
    ColorValue foreground;
};

struct ColorTile
{
    TilePayload payload;
    // Standard methods use a binary bit width or a clear-text maximum
    // component value. Registered binary methods use their signed operand.
    std::int64_t localColorPrecision;
};

enum class ApplicationInheritance { StateList, ApplicationStructure };

class MetafileWriter
{
public:
    virtual ~MetafileWriter() = default;
    virtual void noOp(const std::vector<std::uint8_t> &padding);

    virtual void beginMetafile(std::string_view identifier) = 0;
    virtual void endMetafile() = 0;
    virtual void beginPicture(std::string_view identifier) = 0;
    virtual void segmentTransformation(int name, const SegmentTransform &transform);
    virtual void segmentHighlighting(int name, bool highlighted);
    virtual void segmentDisplayPriority(int name, int priority);
    virtual void segmentPickPriority(int name, int priority);
    virtual void copySegment(int name, const SegmentTransform &transform, bool applySegmentTransform);
    virtual void inheritanceFilter(const std::vector<InheritanceSelector> &selectors, InheritanceSource source);
    virtual void clipInheritance(ClipInheritance value);
    virtual void beginSegment(int name);
    virtual void endSegment();
    virtual void namePrecisionBinary(int width);
    virtual void namePrecisionClearText(int minimum, int maximum);
    virtual void segmentPriorityExtent(int minimum, int maximum);
    virtual void lineClippingMode(ClippingMode mode);
    virtual void markerClippingMode(ClippingMode mode);
    virtual void edgeClippingMode(ClippingMode mode);
    virtual void auxiliaryColor(const ColorValue &color);
    virtual void transparency(bool enabled);
    virtual void transparentCellColor(bool enabled, const ColorValue &color);
    virtual void beginProtectionRegion(int index);
    virtual void endProtectionRegion();
    virtual void protectionRegionIndicator(int index, ProtectionRegionMode mode);
    virtual void beginCompoundLine();
    virtual void endCompoundLine();
    virtual void beginCompoundTextPath();
    virtual void endCompoundTextPath();
    virtual void generalizedTextPathMode(GeneralizedTextPathMode mode);
    virtual void savePrimitiveContext(int name);
    virtual void restorePrimitiveContext(int name);
    virtual void pickIdentifier(int name);
    virtual void beginFigure();
    virtual void endFigure();
    virtual void newRegion();
    virtual void connectingEdge();
    virtual void beginPictureBody() = 0;
    virtual void endPicture() = 0;
    virtual void metafileVersion(int value) = 0;
    virtual void metafileDescription(std::string_view value) = 0;
    virtual void vdcType(VdcType type) = 0;
    virtual void intPrecisionClearText(int min, int max) = 0;
    virtual void intPrecisionBinary(int value) = 0;
    virtual void realPrecisionClearText(float minReal, float maxReal, int digits) = 0;
    virtual void realPrecisionBinary(RealPrecision prec, int expWidth, int mantWidth) = 0;
    virtual void indexPrecisionClearText(int min, int max) = 0;
    virtual void indexPrecisionBinary(int value) = 0;
    virtual void colorPrecisionClearText(int max) = 0;
    virtual void colorPrecisionClearText(std::uint32_t max);
    virtual void colorPrecisionBinary(int value) = 0;
    virtual void colorIndexPrecisionClearText(int max) = 0;
    virtual void colorIndexPrecisionClearText(std::uint32_t max);
    virtual void colorIndexPrecisionBinary(int value) = 0;
    virtual void maximumColorIndex(int max) = 0;
    virtual void maximumColorIndex(ColorIndex max);
    virtual void colorValueExtent(int redMin, int redMax, int greenMin, int greenMax, int blueMin, int blueMax) = 0;
    virtual void maximumVdcExtent(const VdcPoint &first, const VdcPoint &second);
    virtual void pictureDirectory(DirectoryLocationType type, const std::vector<PictureDirectoryEntry> &entries);
    virtual void colorCalibration(const ColorCalibration &calibration);
    virtual void colorModel(ColorModel model);
    virtual void colorValueExtent(const std::array<ColorScaleOffset, 3> &components);
    virtual void colorValueExtent(DirectColor minimum, DirectColor maximum);
    virtual void metafileElementList() = 0;
    virtual void metafileElementList(const std::vector<ElementId> &elements);
    virtual void metafileElementListEntries(const std::vector<MetafileElementEntry> &entries);
    virtual void metafileDefaultsReplacement(const std::function<void(MetafileWriter &)> &write);
    virtual void fontList(std::vector<std::string> const & fonts) = 0;
    virtual void fontProperties(const std::vector<FontProperty> &properties);
    virtual void glyphMapping(const GlyphMapping &mapping);
    virtual void characterSetList(const std::vector<CharacterSetDesignator> &sets);
    virtual void characterSetIndex(int index);
    virtual void alternateCharacterSetIndex(int index);
    virtual void characterCodingAnnouncer(CharCodeAnnouncer value) = 0;
    virtual void textRepresentation(int index, int fontIndex, TextPrecision precision, const RealOperand &expansion,
        const RealOperand &spacing, const ColorValue &color);
    virtual void fillRepresentation(int index, InteriorStyle style, const ColorValue &color, int hatchIndex, int patternIndex);
    virtual void lineRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color);
    virtual void markerRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color);
    virtual void edgeRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color);
    virtual void deviceViewport(Point<int> first, Point<int> second);
    virtual void deviceViewportReal(const RealViewportPoint &first, const RealViewportPoint &second);
    virtual void deviceViewportSpecificationMode(DeviceViewportMode mode, double scaleFactor);
    virtual void deviceViewportMapping(bool forceIsotropic, ViewportHorizontalAlignment horizontal,
        ViewportVerticalAlignment vertical);
    virtual void scalingMode(ScalingMode mode, float value) = 0;
    virtual void colorSelectionMode(ColorMode mode) = 0;
    virtual void lineWidthSpecificationMode(SpecificationMode mode) = 0;
    virtual void markerSizeSpecificationMode(SpecificationMode mode) = 0;
    virtual void edgeWidthSpecificationMode(SpecificationMode mode);
    virtual void vdcExtent(int llx, int lly, int urx, int ury) = 0;
    virtual void vdcExtentReal(const RealVdcPoint &first, const RealVdcPoint &second);
    virtual void backgroundColor(int red, int green, int blue) = 0;
    virtual void backgroundColor(DirectColor color);
    virtual void vdcIntegerPrecisionClearText(int min, int max) = 0;
    virtual void vdcIntegerPrecisionBinary(int value) = 0;
    virtual void vdcRealPrecisionClearText(double minimum, double maximum, int digits);
    virtual void vdcRealPrecisionBinary(RealPrecision prec, int expWidth, int mantWidth);
    virtual void clipRectangle(int llx, int lly, int urx, int ury) = 0;
    virtual void clipRectangleReal(const RealVdcPoint &first, const RealVdcPoint &second);
    virtual void clipIndicator(bool enabled) = 0;
    virtual void polyline(const std::vector<Point<int>> &points) = 0;
    virtual void polylineReal(const std::vector<RealVdcPoint> &points);
    virtual void polymarker(const std::vector<Point<int>> &points) = 0;
    virtual void polymarkerReal(const std::vector<RealVdcPoint> &points);
    virtual void text(Point<int> point, TextFlag flag, std::string_view text) = 0;
    virtual void restrictedText(int width, int height, Point<int> position, TextFlag flag, std::string_view text);
    virtual void restrictedTextReal(const RealVdcCoordinate &width, const RealVdcCoordinate &height,
        const RealVdcPoint &position, TextFlag flag, std::string_view text);
    virtual void appendText(TextFlag flag, std::string_view text);
    virtual void textReal(const RealVdcPoint &point, TextFlag flag, std::string_view text);
    virtual void polygon(const std::vector<Point<int>> &points) = 0;
    virtual void disjointPolyline(const std::vector<Point<int>> &endpoints);
    virtual void disjointPolylineReal(const std::vector<RealVdcPoint> &endpoints);
    virtual void polygonSet(const std::vector<PolygonVertex<int>> &vertices);
    virtual void polygonSetReal(const std::vector<PolygonVertex<RealVdcCoordinate>> &vertices);
    virtual void polylineIncremental(const IncrementalList<Point<int>> &list);
    virtual void polylineIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list);
    virtual void disjointPolylineIncremental(const IncrementalList<Point<int>> &list);
    virtual void disjointPolylineIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list);
    virtual void polymarkerIncremental(const IncrementalList<Point<int>> &list);
    virtual void polymarkerIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list);
    virtual void polygonIncremental(const IncrementalList<Point<int>> &list);
    virtual void polygonIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list);
    virtual void polygonSetIncremental(const IncrementalList<PolygonVertex<int>> &list);
    virtual void polygonSetIncrementalReal(const IncrementalList<PolygonVertex<RealVdcCoordinate>> &list);
    virtual void circularArcThreePoint(Point<int> start, Point<int> intermediate, Point<int> end,
        std::optional<ArcClosure> closure = std::nullopt);
    virtual void circularArcCenterReversed(Point<int> center, Point<int> startVector, Point<int> endVector, int radius);
    virtual void circularArcCenterReversedReal(const RealVdcPoint &center, const RealVdcPoint &startVector,
        const RealVdcPoint &endVector, const RealVdcCoordinate &radius);
    virtual void generalizedDrawingPrimitive(int identifier, const std::vector<Point<int>> &points,
        std::string_view record);
    virtual void generalizedDrawingPrimitiveReal(int identifier, const std::vector<RealVdcPoint> &points,
        std::string_view record);
    // The returned payload uses the current encoding and operand precisions.
    virtual std::string encodeStructuredDataRecord(const StructuredDataRecord &record) const;
    virtual void escape(int identifier, std::string_view record);
    virtual void message(MessageAction action, std::string_view text);
    virtual void applicationData(int identifier, std::string_view record);
    virtual void circularArcCenter(Point<int> center, Point<int> startVector, Point<int> endVector,
        int radius, std::optional<ArcClosure> closure = std::nullopt);
    virtual void ellipticalArc(Point<int> center, Point<int> firstAxis, Point<int> secondAxis,
        Point<int> startVector, Point<int> endVector, std::optional<ArcClosure> closure = std::nullopt);
    virtual void circularArcThreePointReal(const RealVdcPoint & start, const RealVdcPoint & intermediate, const RealVdcPoint & end,
        std::optional<ArcClosure> closure = std::nullopt);
    virtual void circularArcCenterReal(const RealVdcPoint & center, const RealVdcPoint & startVector, const RealVdcPoint & endVector,
        const RealVdcCoordinate &radius, std::optional<ArcClosure> closure = std::nullopt);
    virtual void ellipticalArcReal(const RealVdcPoint & center, const RealVdcPoint & firstAxis, const RealVdcPoint & secondAxis,
        const RealVdcPoint & startVector, const RealVdcPoint & endVector, std::optional<ArcClosure> closure = std::nullopt);
    virtual void hyperbolicArc(const VdcPoint &center, const VdcPoint &transverse,
        const VdcPoint &conjugate, const VdcPoint &startVector, const VdcPoint &endVector);
    virtual void parabolicArc(const VdcPoint &tangentIntersection, const VdcPoint &start, const VdcPoint &end);
    virtual void nonUniformBSpline(const SplineCurve &curve);
    virtual void nonUniformRationalBSpline(const SplineCurve &curve, const std::vector<RealOperand> &weights);
    virtual void polyBezier(BezierContinuity continuity, const std::vector<VdcPoint> &points);
    virtual void symbolLibraryList(const std::vector<std::string> &libraries);
    virtual void symbolLibraryIndex(int index);
    virtual void symbolColor(const ColorValue &color);
    virtual void symbolSize(SymbolScale scale, const NumericOperand &height, const NumericOperand &width);
    virtual void symbolOrientation(const VdcPoint &up, const VdcPoint &base);
    virtual void polySymbolIncremental(int index, const IncrementalList<VdcPoint> &positions);
    virtual void polySymbol(int index, const std::vector<VdcPoint> &positions);
    virtual void beginTileArray(const TileArrayDefinition &definition);
    virtual void endTileArray();
    virtual void bitonalTile(const BitonalTile &tile);
    virtual void tile(const ColorTile &tile);
    virtual void beginApplicationStructure(std::string_view identifier, std::string_view type, ApplicationInheritance inheritance);
    virtual void applicationStructureAttribute(std::string_view type, const StructuredDataRecord &record);
    virtual void beginApplicationStructureBody();
    virtual void endApplicationStructure();
    virtual void applicationStructureDirectory(DirectoryLocationType type, const std::vector<ApplicationDirectoryEntry> &entries);
    virtual void rectangle(Point<int> first, Point<int> second);
    virtual void rectangleReal(const RealVdcPoint &first, const RealVdcPoint &second);
    virtual void circle(Point<int> center, int radius);
    virtual void circleReal(const RealVdcPoint &center, const RealVdcCoordinate &radius);
    virtual void ellipse(Point<int> center, Point<int> firstAxis, Point<int> secondAxis);
    virtual void ellipseReal(const RealVdcPoint &center, const RealVdcPoint &firstAxis, const RealVdcPoint &secondAxis);
    virtual void polygonReal(const std::vector<RealVdcPoint> &points);
    virtual void cellArray(Point<int> p, Point<int> q, Point<int> r, const ColorGrid &grid);
    virtual void cellArrayRows(Point<int> p, Point<int> q, Point<int> r, const ColorRowGrid &grid);
    virtual void cellArrayRuns(Point<int> p, Point<int> q, Point<int> r, const ColorRunGrid &grid);
    virtual void cellArrayReal(const RealVdcPoint &p, const RealVdcPoint &q, const RealVdcPoint &r,
        const ColorGrid &grid);
    virtual void cellArrayRunsReal(const RealVdcPoint &p, const RealVdcPoint &q, const RealVdcPoint &r,
        const ColorRunGrid &grid);
    virtual void cellArrayRowsReal(const RealVdcPoint &p, const RealVdcPoint &q, const RealVdcPoint &r,
        const ColorRowGrid &grid);
    virtual void cellArray(Point<int> c1, Point<int> c2, Point<int> c3, int colorPrecision, int nx, int ny, const int *colors) = 0;
    virtual void lineCap(int cap, int dashCap);
    virtual void lineJoin(int join);
    virtual void lineTypeContinuation(int mode);
    virtual void edgeCap(int cap, int dashCap);
    virtual void edgeJoin(int join);
    virtual void edgeTypeContinuation(int mode);
    virtual void lineTypeInitialOffset(const RealOperand &value);
    virtual void edgeTypeInitialOffset(const RealOperand &value);
    virtual void mitreLimit(const RealOperand &value);
    virtual void lineType(int value) = 0;
    virtual void lineAndEdgeTypeDefinition(int type, const BundleSize &repeatLength, const std::vector<int> &dashes);
    virtual void hatchStyleDefinition(int index, HatchStyle style, const std::array<BundleSize, 4> &directions,
        const BundleSize &dutyCycle, const std::vector<int> &gaps, const std::vector<int> &lineTypes);
    virtual void geometricPatternDefinition(int index, int segment, const VdcPoint &first, const VdcPoint &second);
    virtual void lineWidth(float value) = 0;
    virtual void edgeWidth(float value);
    virtual void edgeWidth(FixedPointReal value);
    virtual void edgeWidth(FloatingPointReal value);
    virtual void lineWidth(FixedPointReal value);
    virtual void lineWidth(FloatingPointReal value);
    virtual void lineColor(int value) = 0;
    virtual void lineColor(ColorValue color);
    virtual void markerType(int value) = 0;
    virtual void markerSize(float value) = 0;
    virtual void markerSize(FixedPointReal value);
    virtual void markerSize(FloatingPointReal value);
    virtual void markerColor(int value) = 0;
    virtual void markerColor(ColorValue color);
    virtual void textFontIndex(int value) = 0;
    virtual void textPrecision(TextPrecision value) = 0;
    virtual void charExpansion(float value) = 0;
    virtual void charExpansion(FixedPointReal value);
    virtual void charExpansion(FloatingPointReal value);
    virtual void charSpacing(float value) = 0;
    virtual void charSpacing(FixedPointReal value);
    virtual void charSpacing(FloatingPointReal value);
    virtual void textColor(int index) = 0;
    virtual void textColor(ColorValue color);
    virtual void charHeight(int value) = 0;
    virtual void charHeightReal(const RealVdcCoordinate &value);
    virtual void charOrientation(int upX, int upY, int baseX, int baseY) = 0;
    virtual void charOrientationReal(const RealVdcPoint &up, const RealVdcPoint &base);
    virtual void textPath(TextPath value) = 0;
    virtual void textAlignment(HorizAlign horiz, VertAlign vert, float contHoriz, float contVert) = 0;
    virtual void textAlignment(HorizAlign horiz, VertAlign vert, FixedPointReal contHoriz, FixedPointReal contVert);
    virtual void textAlignment(HorizAlign horiz, VertAlign vert, FloatingPointReal contHoriz, FloatingPointReal contVert);
    virtual void aspectSourceFlags(const std::vector<AspectSourceFlag> &flags);
    virtual void interiorStyleSpecificationMode(SpecificationMode mode);
    virtual void interpolatedInterior(InterpolationStyle style, const std::vector<BundleSize> &geometry,
        const std::vector<RealOperand> &stages, const std::vector<ColorValue> &colors);
    virtual void textScoreType(const std::vector<TextScoreFlag> &scores);
    virtual void restrictedTextType(int type);
    virtual void interiorStyle(InteriorStyle value) = 0;
    virtual void fillColor(int value) = 0;
    virtual void fillColor(ColorValue color);
    virtual void hatchIndex(int value) = 0;
    virtual void patternIndex(int value) = 0;
    virtual void lineBundleIndex(int index);
    virtual void markerBundleIndex(int index);
    virtual void textBundleIndex(int index);
    virtual void fillBundleIndex(int index);
    virtual void edgeBundleIndex(int index);
    virtual void edgeType(int value);
    virtual void edgeColor(ColorValue color);
    virtual void edgeVisibility(bool enabled);
    virtual void fillReferencePoint(Point<int> point);
    virtual void fillReferencePointReal(const RealVdcPoint &point);
    virtual void patternSize(Point<int> height, Point<int> width);
    virtual void patternSizeReal(const RealVdcPoint &height, const RealVdcPoint &width);
    virtual void patternTable(int index, const ColorGrid &grid);
    virtual void colorTable(int startIndex, std::vector<Color> const &colors) = 0;
    virtual void colorTable(ColorIndex startIndex, const std::vector<DirectColor> &colors);
};

// Output failure may leave a partial prefix in stream. The writer then rejects
// further output, even if the caller clears the stream error state.
std::unique_ptr<MetafileWriter> create(std::ostream &stream, Encoding enc);
std::unique_ptr<MetafileWriter> create(std::ostream &stream, Iso2022ClearText coding);

}
