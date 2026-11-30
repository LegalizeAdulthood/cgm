#pragma once

#include <cgm/cgm.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <variant>
#include <vector>

namespace cgm
{

struct BeginMetafile
{
    std::string identifier;
};

struct NoOp
{
    std::vector<std::uint8_t> data;
};

struct EndMetafile
{
};

struct MetafileVersion
{
    int version;
};

struct MetafileDescription
{
    std::string description;
};

struct MetafileElementList
{
    // Explicit IDs, retained for callers that only use the explicit form.
    std::vector<ElementId> elements;
    std::vector<MetafileElementEntry> entries;
};

struct BeginPicture
{
    std::string identifier;
};

using IntegerVdcRectangle = std::array<Point<std::int64_t>, 2>;
using RealVdcRectangle = std::array<RealVdcPoint, 2>;
using VdcRectangle = std::variant<IntegerVdcRectangle, RealVdcRectangle>;

struct ClippingModes
{
    // An absent mode leaves the interpreter-dependent default in effect.
    std::optional<ClippingMode> line;
    std::optional<ClippingMode> marker;
    std::optional<ClippingMode> edge;
};

enum class ClippingTarget { Line, Marker, Edge };
struct ClippingModeControl { ClippingTarget target; ClippingMode mode; };

struct PrimitiveControlState
{
    bool clippingEnabled;
    VdcRectangle clipRectangle;
    ClippingModes clippingModes;
    std::optional<ColorValue> auxiliaryColor;
    bool transparentBackground;
    std::optional<std::int64_t> pickIdentifier;
};

struct SavePrimitiveContext { std::int64_t name; };
struct RestorePrimitiveContext { std::int64_t name; PrimitiveControlState controls; };
struct PickIdentifier { std::int64_t name; };

struct BeginPictureBody
{
    bool clippingEnabled = true;
    VdcRectangle clipRectangle = IntegerVdcRectangle{{{0, 0}, {32767, 32767}}};
    ClippingModes clippingModes;
};

struct EndPicture
{
};

struct BinaryIntegerPrecision
{
    int width;
};

struct ClearTextIntegerRange
{
    std::int64_t minimum;
    std::int64_t maximum;
};

using IntegerPrecisionValue = std::variant<BinaryIntegerPrecision, ClearTextIntegerRange>;

struct IntegerPrecision
{
    IntegerPrecisionValue value;
};

struct IndexPrecision
{
    IntegerPrecisionValue value;
};

struct BinaryRealPrecision
{
    RealPrecision representation;
    int exponentOrWholeWidth;
    int fractionWidth;
};

struct ClearTextRealPrecision
{
    double minimum;
    double maximum;
    std::int64_t digits;
};

using RealPrecisionValue = std::variant<BinaryRealPrecision, ClearTextRealPrecision>;

struct GeneralRealPrecision
{
    RealPrecisionValue value;
};

struct VdcIntegerPrecision
{
    IntegerPrecisionValue value;
};

struct VdcRealPrecision
{
    RealPrecisionValue value;
};

struct RealPolyline
{
    std::vector<RealVdcPoint> points;
};

struct IntegerPolyline
{
    std::vector<Point<std::int64_t>> points;
};

using VdcPointList = std::variant<std::vector<Point<std::int64_t>>, std::vector<RealVdcPoint>>;

struct Polymarker
{
    VdcPointList points;
};

struct Polygon
{
    VdcPointList points;
};

struct MaximumVdcExtent { VdcRectangle corners; };

enum class DirectoryLocationUnit { Octets, Characters };
struct ApplicationStructureDirectory
{
    DirectoryLocationType type;
    DirectoryLocationUnit unit;
    std::vector<ApplicationDirectoryEntry> entries;
};

struct PictureDirectory
{
    DirectoryLocationType type;
    DirectoryLocationUnit unit;
    std::vector<PictureDirectoryEntry> entries;
};

struct VdcExtent
{
    VdcRectangle corners;
};

struct ClipRectangle
{
    VdcRectangle corners;
};

struct ClipIndicator
{
    bool enabled;
};

struct PictureScaling
{
    ScalingMode mode;
    double factor;
};

enum class SizeAttribute { LineWidth, MarkerSize, EdgeWidth, Interior };

struct SizeSpecification
{
    SizeAttribute attribute;
    SpecificationMode mode;
};

struct AttributeSize
{
    SizeAttribute attribute;
    SpecificationMode mode;
    NumericOperand value;
};


struct InterpolatedInterior
{
    InterpolationStyle style;
    SpecificationMode mode;
    std::vector<NumericOperand> geometry;
    std::vector<RealOperand> stages;
    std::vector<ColorValue> colors;
};

struct FillReferencePoint { VdcPoint point; };
struct PatternSize
{
    VdcPoint height;
    VdcPoint width;
    SpecificationMode mode = SpecificationMode::Absolute;
};

struct DisjointPolyline { VdcPointList points; };

struct FlaggedVdcPoint
{
    VdcPoint point;
    PolygonEdge edge;
};

struct PolygonSet { std::vector<FlaggedVdcPoint> vertices; };

struct Rectangle { VdcRectangle corners; };
struct Circle { VdcPoint center; NumericOperand radius; };
struct Ellipse { VdcPoint center; VdcPoint firstAxis; VdcPoint secondAxis; };

struct CircularArcThreePoint
{
    VdcPoint start;
    VdcPoint intermediate;
    VdcPoint end;
    std::optional<ArcClosure> closure;
};

struct CircularArcCenter
{
    VdcPoint center;
    VdcPoint startVector;
    VdcPoint endVector;
    NumericOperand radius;
    std::optional<ArcClosure> closure;
};

struct CircularArcCenterReversed
{
    VdcPoint center;
    VdcPoint startVector;
    VdcPoint endVector;
    NumericOperand radius;
};

struct BeginApplicationStructure
{
    std::string identifier;
    std::string type;
    ApplicationInheritance inheritance;
};

struct ApplicationStructureAttribute { std::string type; StructuredDataRecord record; };
struct BeginApplicationStructureBody {};
struct EndApplicationStructure {};

struct BeginTileArray { TileArrayDefinition definition; };
struct EndTileArray {};

struct HyperbolicArc
{
    VdcPoint center;
    VdcPoint transverse;
    VdcPoint conjugate;
    VdcPoint startVector;
    VdcPoint endVector;
};

struct ParabolicArc
{
    VdcPoint tangentIntersection;
    VdcPoint start;
    VdcPoint end;
};

struct NonUniformBSpline { SplineCurve curve; };
struct NonUniformRationalBSpline { SplineCurve curve; std::vector<RealOperand> weights; };
struct PolySymbol { std::int64_t index; VdcPointList positions; };
struct PolyBezier { BezierContinuity continuity; VdcPointList points; };

struct EllipticalArc
{
    Ellipse ellipse;
    VdcPoint startVector;
    VdcPoint endVector;
    std::optional<ArcClosure> closure;
};

struct CellArray
{
    VdcPoint p;
    VdcPoint q;
    VdcPoint r;
    ColorGrid grid;
};

struct CharacterExpansion { RealOperand factor; };
struct CharacterSpacing { RealOperand spacing; };
struct TextScoreType { std::vector<TextScoreFlag> scores; };
struct RestrictedTextType { std::int64_t type; };

enum class StrokeTarget { Line, Edge };
struct StrokeCap { StrokeTarget target; std::int64_t cap; std::int64_t dashCap; };
struct StrokeJoin { StrokeTarget target; std::int64_t join; };
struct StrokeContinuation { StrokeTarget target; std::int64_t mode; };
struct StrokeInitialOffset { StrokeTarget target; RealOperand offset; };
struct MitreLimit { RealOperand value; };

struct TextAlignment
{
    HorizAlign horizontal;
    VertAlign vertical;
    RealOperand continuousHorizontal;
    RealOperand continuousVertical;
};

struct TextElement
{
    VdcPoint position;
    TextFlag flag;
    std::string text;
};

struct RestrictedText
{
    NumericOperand width;
    NumericOperand height;
    VdcPoint position;
    TextFlag flag;
    std::string text;
};

struct AppendText
{
    TextFlag flag;
    std::string text;
};

struct CharacterHeight
{
    NumericOperand value;
};

struct CharacterOrientation
{
    VdcPoint up;
    VdcPoint base;
};

struct ClearTextColorLimit
{
    std::uint32_t maximum;
};

using ColorPrecisionValue = std::variant<BinaryIntegerPrecision, ClearTextColorLimit>;

struct ColorPrecision { ColorPrecisionValue value; };
struct ColorIndexPrecision { ColorPrecisionValue value; };
struct MaximumColorIndex { ColorIndex index; };
struct SymbolLibraries { std::vector<std::string> names; };
struct SymbolLibraryIndex { std::int64_t index; };
struct SymbolColor { ColorValue value; };
struct SymbolSize { SymbolScale scale; NumericOperand height; NumericOperand width; };
struct SymbolOrientation { VdcPoint up; VdcPoint base; };

struct FontProperties { std::vector<FontProperty> values; };
struct ColorScaleOffsetExtent { std::array<ColorScaleOffset, 3> components; };
struct ColorValueExtent { DirectColor minimum; DirectColor maximum; };
struct BackgroundColor { DirectColor value; };

enum class BundleKind { Line, Marker, Text, Fill, Edge };
struct BundleIndex { BundleKind kind; std::int64_t index; };

enum class TypeAttributeKind { Line, Marker, Edge };
struct TypeAttribute { TypeAttributeKind kind; std::int64_t value; };

struct EdgeVisibility { bool enabled; };

struct FontListDescriptor { std::vector<std::string> names; };
struct CharacterSetList { std::vector<CharacterSetDesignator> sets; };
struct TextFontIndex { std::int64_t index; };
struct CharacterSetIndex { std::int64_t index; bool alternate; };

struct AspectSourceFlags { std::vector<AspectSourceFlag> flags; };
struct HatchIndexAttribute { std::int64_t index; };
struct PatternIndexAttribute { std::int64_t index; };

enum class ColorAttributeKind { Line, Marker, Text, Fill, Edge };
struct ColorAttribute
{
    ColorAttributeKind kind;
    ColorValue value;
};

struct ColorTable
{
    ColorIndex startIndex;
    std::vector<DirectColor> colors;
};

struct PatternTable
{
    int index;
    ColorGrid grid;
};

using IntegerViewportCorners = std::array<Point<std::int64_t>, 2>;
using RealViewportCorners = std::array<RealViewportPoint, 2>;

struct DeviceViewport
{
    DeviceViewportMode mode;
    std::variant<IntegerViewportCorners, RealViewportCorners> corners;
};

struct TextRepresentation
{
    std::int64_t index;
    std::int64_t fontIndex;
    TextPrecision precision;
    RealOperand expansion;
    RealOperand spacing;
    ColorValue color;
};

struct FillRepresentation
{
    std::int64_t index;
    InteriorStyle style;
    ColorValue color;
    std::int64_t hatchIndex;
    std::int64_t patternIndex;
};

struct HatchStyleDefinition
{
    std::int64_t index;
    HatchStyle style;
    SpecificationMode mode;
    std::array<NumericOperand, 4> directions;
    NumericOperand dutyCycle;
    std::vector<std::int64_t> gaps;
    std::vector<std::int64_t> lineTypes;
};

struct GeometricPatternDefinition
{
    std::int64_t index;
    std::int64_t segment;
    VdcPoint first;
    VdcPoint second;
};

struct LineAndEdgeTypeDefinition
{
    std::int64_t type;
    SpecificationMode mode;
    NumericOperand repeatLength;
    std::vector<std::int64_t> dashes;
};

struct LineRepresentation
{
    std::int64_t index;
    std::int64_t type;
    AttributeSize width;
    ColorValue color;
};

struct MarkerRepresentation
{
    std::int64_t index;
    std::int64_t type;
    AttributeSize size;
    ColorValue color;
};

struct EdgeRepresentation
{
    std::int64_t index;
    std::int64_t type;
    AttributeSize width;
    ColorValue color;
};

struct DeviceViewportSpecification { DeviceViewportMode mode; double scaleFactor; };

struct DeviceViewportMapping
{
    bool forceIsotropic;
    ViewportHorizontalAlignment horizontal;
    ViewportVerticalAlignment vertical;
};

struct GeneralizedDrawingPrimitive
{
    std::int64_t identifier;
    VdcPointList points;
    std::string record;
};

struct SegmentTransformation { std::int64_t name; SegmentTransform transform; };
struct SegmentHighlighting { std::int64_t name; bool highlighted; };
struct SegmentDisplayPriority { std::int64_t name; std::int64_t priority; };
struct SegmentPickPriority { std::int64_t name; std::int64_t priority; };

struct CopySegment { std::int64_t name; SegmentTransform transform; bool applySegmentTransform; };
struct InheritanceFilter { std::vector<InheritanceSelector> selectors; InheritanceSource source; };
struct AuxiliaryColor { ColorValue color; };
struct Transparency { bool enabled; };
struct TransparentCellColor { bool enabled; ColorValue color; };

struct BeginSegment { std::int64_t name; };
struct EndSegment {};
struct NamePrecision { std::variant<BinaryIntegerPrecision, ClearTextIntegerRange> value; };
struct SegmentPriorityExtent { std::int64_t minimum; std::int64_t maximum; };

struct BeginProtectionRegion { std::int64_t index; };
struct EndProtectionRegion {};
struct ProtectionRegionIndicator { std::int64_t index; ProtectionRegionMode mode; };

struct BeginCompoundLine {};
struct EndCompoundLine {};
struct BeginCompoundTextPath {};
struct EndCompoundTextPath {};
struct GeneralizedTextPath { GeneralizedTextPathMode mode; };

struct BeginFigure {};
struct EndFigure {};
struct NewRegion {};
struct ConnectingEdge {};

struct EscapeRecord { std::int64_t identifier; std::string record; };
struct MetafileMessage { MessageAction action; std::string text; };
struct ApplicationData { std::int64_t identifier; std::string record; };

struct MetafileDefaultElements;

struct MetafileDefaultsReplacement
{
    std::shared_ptr<const MetafileDefaultElements> payload;
};

using Element = std::variant<BeginMetafile, NoOp, EndMetafile, MetafileVersion, MetafileDescription,
    MetafileElementList, BeginPicture, BeginPictureBody, EndPicture, IntegerPrecision, IndexPrecision,
    GeneralRealPrecision, VdcType, VdcIntegerPrecision, IntegerPolyline, VdcRealPrecision, RealPolyline,
    Polymarker, Polygon, DisjointPolyline, PolygonSet, Rectangle, Circle, Ellipse,
    CircularArcThreePoint, CircularArcCenter, CircularArcCenterReversed, EllipticalArc, BeginApplicationStructure, ApplicationStructureAttribute, BeginApplicationStructureBody, EndApplicationStructure,
    BeginTileArray, EndTileArray, BitonalTile, ColorTile, HyperbolicArc, ParabolicArc, NonUniformBSpline, NonUniformRationalBSpline, PolyBezier, PolySymbol, VdcExtent, MaximumVdcExtent, PictureDirectory, ApplicationStructureDirectory, ClipRectangle, ClipIndicator, PictureScaling, SizeSpecification, AttributeSize, TextElement, RestrictedText, AppendText, CharacterHeight, CharacterOrientation,
    ColorPrecision, ColorIndexPrecision, MaximumColorIndex, ColorValueExtent, ColorScaleOffsetExtent, ColorModel, ColorCalibration, ColorMode, BackgroundColor, ColorAttribute, ColorTable, CellArray, PatternTable, FillReferencePoint, PatternSize, BundleIndex, TypeAttribute, EdgeVisibility, InteriorStyle, HatchIndexAttribute, PatternIndexAttribute,
    AspectSourceFlags, FontListDescriptor, FontProperties, GlyphMapping, SymbolLibraries,
    SymbolLibraryIndex, SymbolColor, SymbolSize, SymbolOrientation, CharacterSetList, CharCodeAnnouncer, TextFontIndex,
    CharacterSetIndex, TextPrecision, TextPath, CharacterExpansion, CharacterSpacing, TextAlignment, TextScoreType, RestrictedTextType,
    InterpolatedInterior, StrokeCap, StrokeJoin, StrokeContinuation, StrokeInitialOffset, MitreLimit,
    DeviceViewport, DeviceViewportSpecification, DeviceViewportMapping,
    HatchStyleDefinition, GeometricPatternDefinition, LineAndEdgeTypeDefinition, LineRepresentation, MarkerRepresentation, EdgeRepresentation, TextRepresentation, FillRepresentation,
    SavePrimitiveContext, RestorePrimitiveContext, PickIdentifier, AuxiliaryColor, Transparency, TransparentCellColor, ClippingModeControl, SegmentTransformation, SegmentHighlighting, SegmentDisplayPriority, SegmentPickPriority,
    CopySegment, InheritanceFilter, ClipInheritance, BeginSegment, EndSegment, NamePrecision, SegmentPriorityExtent, BeginProtectionRegion, EndProtectionRegion, ProtectionRegionIndicator, BeginCompoundLine, EndCompoundLine, BeginCompoundTextPath, EndCompoundTextPath, GeneralizedTextPath,
    BeginFigure, EndFigure, NewRegion, ConnectingEdge, GeneralizedDrawingPrimitive, EscapeRecord, MetafileMessage, ApplicationData, MetafileDefaultsReplacement>;

struct MetafileDefaultElements
{
    std::vector<Element> elements;
};

enum class ReadErrorKind { Malformed, Truncated, IoFailure, Unsupported, LimitExceeded };

// Byte offset from the input start. Clear-text line and column are one-based.
struct ReadLocation
{
    std::size_t offset = 0;
    std::size_t line = 0;
    std::size_t column = 0;
};

class ReadError : public std::runtime_error
{
public:
    ReadError(ReadErrorKind kind, ReadLocation location, std::optional<ElementId> element,
        const char *message);

    const ReadErrorKind kind;
    const ReadLocation location;
    const std::optional<ElementId> element;
};

struct ReadLimits
{
    // Counts binary payload bytes or clear-text element bytes, including its name.
    std::size_t elementBytes = 64 * 1024 * 1024;
    std::size_t binaryPartitions = 65536;
    std::size_t clearTokens = 1000000;
    std::size_t defaultElements = 65536;
};

class MetafileReader
{
public:
    virtual ~MetafileReader() = default;
    // Includes EndMetafile, then returns nullopt. Read errors are terminal.
    // Decode a payload whose schema is known to use SDR, using the current precisions.
    virtual StructuredDataRecord decodeStructuredDataRecord(std::string_view encoded) const;
    virtual std::optional<Element> next() = 0;
};

// The caller owns the stream and keeps it alive for the reader.
std::unique_ptr<MetafileReader> createReader(std::istream &stream, Encoding encoding);
std::unique_ptr<MetafileReader> createReader(std::istream &stream, Iso2022ClearText coding);
std::unique_ptr<MetafileReader> createReader(std::istream &stream, Encoding encoding, const ReadLimits &limits);
std::unique_ptr<MetafileReader> createReader(std::istream &stream, Iso2022ClearText coding, const ReadLimits &limits);

}
