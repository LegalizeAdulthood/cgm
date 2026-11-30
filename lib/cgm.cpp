#include <iostream>
#include <memory>
#include <stdexcept>

#include <cgm/cgm.h>

#include "binary.h"
#include "clear_text.h"

namespace cgm
{

[[noreturn]] static void rejectExactFixedPoint()
{
    throw std::logic_error("Exact fixed-point operands require a binary writer");
}

void MetafileWriter::lineWidth(FixedPointReal value)
{
    rejectExactFixedPoint();
}

void MetafileWriter::markerSize(FixedPointReal value)
{
    rejectExactFixedPoint();
}

void MetafileWriter::charExpansion(FixedPointReal value)
{
    rejectExactFixedPoint();
}

void MetafileWriter::charSpacing(FixedPointReal value)
{
    rejectExactFixedPoint();
}

void MetafileWriter::textAlignment(
    HorizAlign horiz, VertAlign vert, FixedPointReal contHoriz, FixedPointReal contVert)
{
    rejectExactFixedPoint();
}

[[noreturn]] static void rejectDoublePrecision()
{
    throw std::logic_error("Double-precision real operands require a binary writer");
}

void MetafileWriter::lineWidth(FloatingPointReal value)
{
    rejectDoublePrecision();
}

void MetafileWriter::markerSize(FloatingPointReal value)
{
    rejectDoublePrecision();
}

void MetafileWriter::charExpansion(FloatingPointReal value)
{
    rejectDoublePrecision();
}

void MetafileWriter::charSpacing(FloatingPointReal value)
{
    rejectDoublePrecision();
}

void MetafileWriter::textAlignment(
    HorizAlign horiz, VertAlign vert, FloatingPointReal contHoriz, FloatingPointReal contVert)
{
    rejectDoublePrecision();
}

void MetafileWriter::metafileElementList(const std::vector<ElementId> &elements)
{
    throw std::logic_error("Explicit element lists are unsupported by this writer");
}

void MetafileWriter::metafileElementListEntries(const std::vector<MetafileElementEntry> &entries)
{
    throw std::logic_error("Mixed element lists are unsupported by this writer");
}

void MetafileWriter::vdcRealPrecisionClearText(double minimum, double maximum, int digits)
{
    throw std::logic_error("Clear-text VDC real precision is unsupported by this writer");
}

void MetafileWriter::vdcRealPrecisionBinary(RealPrecision prec, int expWidth, int mantWidth)
{
    throw std::logic_error("Binary VDC real precision is unsupported by this writer");
}

void MetafileWriter::polylineReal(const std::vector<RealVdcPoint> &points)
{
    throw std::logic_error("Real VDC polylines are unsupported by this writer");
}

void MetafileWriter::polymarkerReal(const std::vector<RealVdcPoint> &points)
{
    throw std::logic_error("Real VDC polymarker is unsupported by this writer");
}

void MetafileWriter::polygonReal(const std::vector<RealVdcPoint> &points)
{
    throw std::logic_error("Real VDC polygon is unsupported by this writer");
}

void MetafileWriter::vdcExtentReal(const RealVdcPoint &first, const RealVdcPoint &second)
{
    throw std::logic_error("Real VDC rectangles are unsupported by this writer");
}

void MetafileWriter::clipRectangleReal(const RealVdcPoint &first, const RealVdcPoint &second)
{
    throw std::logic_error("Real VDC rectangles are unsupported by this writer");
}

void MetafileWriter::edgeWidthSpecificationMode(SpecificationMode mode)
{
    throw std::logic_error("Edge width specification is unsupported by this writer");
}

void MetafileWriter::lineCap(int cap, int dashCap)
{
    throw std::logic_error("lineCap is not supported");
}

void MetafileWriter::lineJoin(int join)
{
    throw std::logic_error("lineJoin is not supported");
}

void MetafileWriter::lineTypeContinuation(int mode)
{
    throw std::logic_error("lineTypeContinuation is not supported");
}

void MetafileWriter::edgeCap(int cap, int dashCap)
{
    throw std::logic_error("edgeCap is not supported");
}

void MetafileWriter::edgeJoin(int join)
{
    throw std::logic_error("edgeJoin is not supported");
}

void MetafileWriter::edgeTypeContinuation(int mode)
{
    throw std::logic_error("edgeTypeContinuation is not supported");
}

void MetafileWriter::lineTypeInitialOffset(const RealOperand &value)
{
    throw std::logic_error("lineTypeInitialOffset is not supported");
}

void MetafileWriter::edgeTypeInitialOffset(const RealOperand &value)
{
    throw std::logic_error("edgeTypeInitialOffset is not supported");
}

void MetafileWriter::mitreLimit(const RealOperand &value)
{
    throw std::logic_error("mitreLimit is not supported");
}

void MetafileWriter::lineAndEdgeTypeDefinition(int type, const BundleSize &repeatLength, const std::vector<int> &dashes)
{
    throw std::logic_error("lineAndEdgeTypeDefinition is not supported");
}

void MetafileWriter::interiorStyleSpecificationMode(SpecificationMode mode)
{
    throw std::logic_error("Interior style specification mode is not supported");
}

void MetafileWriter::interpolatedInterior(InterpolationStyle style, const std::vector<BundleSize> &geometry,
        const std::vector<RealOperand> &stages, const std::vector<ColorValue> &colors)
{
    throw std::logic_error("Interpolated interior is not supported");
}

void MetafileWriter::hatchStyleDefinition(int index, HatchStyle style, const std::array<BundleSize, 4> &directions,
    const BundleSize &dutyCycle, const std::vector<int> &gaps, const std::vector<int> &lineTypes)
{
    throw std::logic_error("Pattern descriptor is not supported");
}

void MetafileWriter::geometricPatternDefinition(int index, int segment, const VdcPoint &first, const VdcPoint &second)
{
    throw std::logic_error("Pattern descriptor is not supported");
}

void MetafileWriter::textScoreType(const std::vector<TextScoreFlag> &scores)
{
    throw std::logic_error("textScoreType is not supported");
}

void MetafileWriter::restrictedTextType(int type)
{
    throw std::logic_error("restrictedTextType is not supported");
}

void MetafileWriter::edgeWidth(float value)
{
    throw std::logic_error("Edge width is unsupported by this writer");
}

void MetafileWriter::edgeWidth(FixedPointReal value)
{
    rejectExactFixedPoint();
}

void MetafileWriter::edgeWidth(FloatingPointReal value)
{
    rejectDoublePrecision();
}

void MetafileWriter::noOp(const std::vector<std::uint8_t> &padding)
{
    throw std::logic_error("NO-OP padding requires a binary writer");
}

void MetafileWriter::textReal(const RealVdcPoint &point, TextFlag flag, std::string_view text)
{
    throw std::logic_error("Real VDC text is unsupported by this writer");
}

void MetafileWriter::charHeightReal(const RealVdcCoordinate &value)
{
    throw std::logic_error("Real VDC character height is unsupported by this writer");
}

void MetafileWriter::charOrientationReal(const RealVdcPoint &up, const RealVdcPoint &base)
{
    throw std::logic_error("Real VDC character orientation is unsupported by this writer");
}

void MetafileWriter::colorPrecisionClearText(std::uint32_t max)
{
    throw std::logic_error("Typed colour operands are unsupported by this writer");
}

void MetafileWriter::colorIndexPrecisionClearText(std::uint32_t max)
{
    throw std::logic_error("Typed colour operands are unsupported by this writer");
}

void MetafileWriter::maximumColorIndex(ColorIndex max)
{
    throw std::logic_error("Typed colour operands are unsupported by this writer");
}

void MetafileWriter::maximumVdcExtent(const VdcPoint &first, const VdcPoint &second)
{
    throw std::logic_error("Maximum VDC extent is not supported");
}

void MetafileWriter::pictureDirectory(DirectoryLocationType type, const std::vector<PictureDirectoryEntry> &entries)
{
    throw std::logic_error("Picture directory is not supported");
}

void MetafileWriter::hyperbolicArc(const VdcPoint &center, const VdcPoint &transverse,
    const VdcPoint &conjugate, const VdcPoint &startVector, const VdcPoint &endVector)
{
    throw std::logic_error("Conic arcs are not supported");
}

void MetafileWriter::parabolicArc(const VdcPoint &tangentIntersection, const VdcPoint &start, const VdcPoint &end)
{
    throw std::logic_error("Conic arcs are not supported");
}

void MetafileWriter::nonUniformBSpline(const SplineCurve &curve)
{
    throw std::logic_error("nonUniformBSpline is not supported");
}

void MetafileWriter::nonUniformRationalBSpline(const SplineCurve &curve, const std::vector<RealOperand> &weights)
{
    throw std::logic_error("nonUniformRationalBSpline is not supported");
}

void MetafileWriter::polyBezier(BezierContinuity continuity, const std::vector<VdcPoint> &points)
{
    throw std::logic_error("polyBezier is not supported");
}

void MetafileWriter::symbolLibraryList(const std::vector<std::string> &libraries)
{
    throw std::logic_error("symbolLibraryList is not supported");
}

void MetafileWriter::symbolLibraryIndex(int index)
{
    throw std::logic_error("symbolLibraryIndex is not supported");
}

void MetafileWriter::symbolColor(const ColorValue &color)
{
    throw std::logic_error("symbolColor is not supported");
}

void MetafileWriter::symbolSize(SymbolScale scale, const NumericOperand &height, const NumericOperand &width)
{
    throw std::logic_error("symbolSize is not supported");
}

void MetafileWriter::symbolOrientation(const VdcPoint &up, const VdcPoint &base)
{
    throw std::logic_error("symbolOrientation is not supported");
}

void MetafileWriter::polySymbolIncremental(int index, const IncrementalList<VdcPoint> &positions)
{
    throw std::logic_error("Incremental symbols require clear-text encoding");
}

void MetafileWriter::polySymbol(int index, const std::vector<VdcPoint> &positions)
{
    throw std::logic_error("polySymbol is not supported");
}

void MetafileWriter::beginTileArray(const TileArrayDefinition &definition)
{
    throw std::logic_error("beginTileArray is not supported");
}

void MetafileWriter::endTileArray()
{
    throw std::logic_error("endTileArray is not supported");
}

void MetafileWriter::bitonalTile(const BitonalTile &tile)
{
    throw std::logic_error("bitonalTile is not supported");
}

void MetafileWriter::tile(const ColorTile &tile)
{
    throw std::logic_error("tile is not supported");
}

void MetafileWriter::beginApplicationStructure(std::string_view identifier, std::string_view type, ApplicationInheritance inheritance)
{
    throw std::logic_error("beginApplicationStructure is not supported");
}

void MetafileWriter::applicationStructureAttribute(std::string_view type, const StructuredDataRecord &record)
{
    throw std::logic_error("applicationStructureAttribute is not supported");
}

void MetafileWriter::beginApplicationStructureBody()
{
    throw std::logic_error("beginApplicationStructureBody is not supported");
}

void MetafileWriter::endApplicationStructure()
{
    throw std::logic_error("endApplicationStructure is not supported");
}

void MetafileWriter::applicationStructureDirectory(DirectoryLocationType type, const std::vector<ApplicationDirectoryEntry> &entries)
{
    throw std::logic_error("applicationStructureDirectory is not supported");
}

void MetafileWriter::colorCalibration(const ColorCalibration &calibration)
{
    throw std::logic_error("Colour calibration is not supported");
}

void MetafileWriter::fontProperties(const std::vector<FontProperty> &properties)
{
    throw std::logic_error("Font properties are not supported");
}

void MetafileWriter::glyphMapping(const GlyphMapping &mapping)
{
    throw std::logic_error("Glyph mapping is not supported");
}

void MetafileWriter::colorModel(ColorModel model)
{
    throw std::logic_error("Colour model is not supported");
}

void MetafileWriter::colorValueExtent(const std::array<ColorScaleOffset, 3> &components)
{
    throw std::logic_error("Scale and offset colour extent is not supported");
}

void MetafileWriter::colorValueExtent(DirectColor minimum, DirectColor maximum)
{
    throw std::logic_error("Typed colour operands are unsupported by this writer");
}

void MetafileWriter::backgroundColor(DirectColor color)
{
    throw std::logic_error("Typed colour operands are unsupported by this writer");
}

void MetafileWriter::cellArray(Point<int> p, Point<int> q, Point<int> r, const ColorGrid &grid)
{
    throw std::logic_error("Counted cell arrays are unsupported by this writer");
}

void MetafileWriter::cellArrayRows(Point<int> p, Point<int> q, Point<int> r, const ColorRowGrid &grid)
{
    throw std::logic_error("Grouped cell arrays are unsupported by this writer");
}

void MetafileWriter::cellArrayRuns(Point<int> p, Point<int> q, Point<int> r, const ColorRunGrid &grid)
{
    throw std::logic_error("Run-length cell arrays are unsupported by this writer");
}

void MetafileWriter::cellArrayReal(const RealVdcPoint &p, const RealVdcPoint &q, const RealVdcPoint &r,
    const ColorGrid &grid)
{
    throw std::logic_error("Real cell arrays are unsupported by this writer");
}

void MetafileWriter::cellArrayRunsReal(const RealVdcPoint &p, const RealVdcPoint &q, const RealVdcPoint &r,
    const ColorRunGrid &grid)
{
    throw std::logic_error("Real run-length cell arrays are unsupported by this writer");
}

void MetafileWriter::cellArrayRowsReal(const RealVdcPoint &p, const RealVdcPoint &q, const RealVdcPoint &r,
    const ColorRowGrid &grid)
{
    throw std::logic_error("Real grouped cell arrays are unsupported by this writer");
}

void MetafileWriter::lineBundleIndex(int index)
{
    throw std::logic_error("This CGM attribute is unsupported by this writer");
}

void MetafileWriter::markerBundleIndex(int index)
{
    throw std::logic_error("This CGM attribute is unsupported by this writer");
}

void MetafileWriter::textBundleIndex(int index)
{
    throw std::logic_error("This CGM attribute is unsupported by this writer");
}

void MetafileWriter::fillBundleIndex(int index)
{
    throw std::logic_error("This CGM attribute is unsupported by this writer");
}

void MetafileWriter::edgeBundleIndex(int index)
{
    throw std::logic_error("This CGM attribute is unsupported by this writer");
}

void MetafileWriter::edgeType(int value)
{
    throw std::logic_error("This CGM attribute is unsupported by this writer");
}

void MetafileWriter::edgeColor(ColorValue color)
{
    throw std::logic_error("This CGM attribute is unsupported by this writer");
}

void MetafileWriter::edgeVisibility(bool enabled)
{
    throw std::logic_error("This CGM attribute is unsupported by this writer");
}

void MetafileWriter::fillReferencePoint(Point<int> point)
{
    throw std::logic_error("Fill geometry is unsupported by this writer");
}

void MetafileWriter::fillReferencePointReal(const RealVdcPoint &point)
{
    throw std::logic_error("Fill geometry is unsupported by this writer");
}

void MetafileWriter::patternSize(Point<int> height, Point<int> width)
{
    throw std::logic_error("Fill geometry is unsupported by this writer");
}

void MetafileWriter::patternSizeReal(const RealVdcPoint &height, const RealVdcPoint &width)
{
    throw std::logic_error("Fill geometry is unsupported by this writer");
}

void MetafileWriter::characterSetList(const std::vector<CharacterSetDesignator> &sets)
{
    throw std::logic_error("Character sets are unsupported by this writer");
}

void MetafileWriter::characterSetIndex(int index)
{
    throw std::logic_error("Character sets are unsupported by this writer");
}

void MetafileWriter::alternateCharacterSetIndex(int index)
{
    throw std::logic_error("Character sets are unsupported by this writer");
}

void MetafileWriter::restrictedText(int width, int height, Point<int> position, TextFlag flag, std::string_view text)
{
    throw std::logic_error("Continued text is unsupported by this writer");
}

void MetafileWriter::restrictedTextReal(const RealVdcCoordinate &width, const RealVdcCoordinate &height,
        const RealVdcPoint &position, TextFlag flag, std::string_view text)
{
    throw std::logic_error("Continued text is unsupported by this writer");
}

void MetafileWriter::appendText(TextFlag flag, std::string_view text)
{
    throw std::logic_error("Continued text is unsupported by this writer");
}

void MetafileWriter::disjointPolyline(const std::vector<Point<int>> &endpoints)
{
    throw std::logic_error("This point-list primitive is unsupported by this writer");
}

void MetafileWriter::disjointPolylineReal(const std::vector<RealVdcPoint> &endpoints)
{
    throw std::logic_error("This point-list primitive is unsupported by this writer");
}

void MetafileWriter::polygonSet(const std::vector<PolygonVertex<int>> &vertices)
{
    throw std::logic_error("This point-list primitive is unsupported by this writer");
}

void MetafileWriter::polygonSetReal(const std::vector<PolygonVertex<RealVdcCoordinate>> &vertices)
{
    throw std::logic_error("This point-list primitive is unsupported by this writer");
}

void MetafileWriter::polylineIncremental(const IncrementalList<Point<int>> &list)
{
    throw std::logic_error("Incremental point lists require clear-text encoding");
}

void MetafileWriter::polylineIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list)
{
    throw std::logic_error("Incremental point lists require clear-text encoding");
}

void MetafileWriter::disjointPolylineIncremental(const IncrementalList<Point<int>> &list)
{
    throw std::logic_error("Incremental point lists require clear-text encoding");
}

void MetafileWriter::disjointPolylineIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list)
{
    throw std::logic_error("Incremental point lists require clear-text encoding");
}

void MetafileWriter::polymarkerIncremental(const IncrementalList<Point<int>> &list)
{
    throw std::logic_error("Incremental point lists require clear-text encoding");
}

void MetafileWriter::polymarkerIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list)
{
    throw std::logic_error("Incremental point lists require clear-text encoding");
}

void MetafileWriter::polygonIncremental(const IncrementalList<Point<int>> &list)
{
    throw std::logic_error("Incremental point lists require clear-text encoding");
}

void MetafileWriter::polygonIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list)
{
    throw std::logic_error("Incremental point lists require clear-text encoding");
}

void MetafileWriter::polygonSetIncremental(const IncrementalList<PolygonVertex<int>> &list)
{
    throw std::logic_error("Incremental point lists require clear-text encoding");
}

void MetafileWriter::polygonSetIncrementalReal(const IncrementalList<PolygonVertex<RealVdcCoordinate>> &list)
{
    throw std::logic_error("Incremental point lists require clear-text encoding");
}

void MetafileWriter::circularArcThreePoint(Point<int> start, Point<int> intermediate, Point<int> end,
        std::optional<ArcClosure> closure)
{
    throw std::logic_error("Arcs are unsupported by this writer");
}

void MetafileWriter::circularArcCenterReversed(Point<int> center, Point<int> startVector, Point<int> endVector, int radius)
{
    throw std::logic_error("Reversed centre arcs are unsupported by this writer");
}

void MetafileWriter::circularArcCenterReversedReal(const RealVdcPoint &center, const RealVdcPoint &startVector,
        const RealVdcPoint &endVector, const RealVdcCoordinate &radius)
{
    throw std::logic_error("Reversed centre arcs are unsupported by this writer");
}

void MetafileWriter::textRepresentation(int index, int fontIndex, TextPrecision precision, const RealOperand &expansion,
        const RealOperand &spacing, const ColorValue &color)
{
    throw std::logic_error("This bundle representation is unsupported");
}

void MetafileWriter::fillRepresentation(int index, InteriorStyle style, const ColorValue &color, int hatchIndex, int patternIndex)
{
    throw std::logic_error("This bundle representation is unsupported");
}

void MetafileWriter::segmentTransformation(int name, const SegmentTransform &transform)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::segmentHighlighting(int name, bool highlighted)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::segmentDisplayPriority(int name, int priority)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::segmentPickPriority(int name, int priority)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::copySegment(int name, const SegmentTransform &transform, bool applySegmentTransform)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::inheritanceFilter(const std::vector<InheritanceSelector> &selectors, InheritanceSource source)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::clipInheritance(ClipInheritance value)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::beginSegment(int name)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::endSegment()
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::namePrecisionBinary(int width)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::namePrecisionClearText(int minimum, int maximum)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::segmentPriorityExtent(int minimum, int maximum)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::lineClippingMode(ClippingMode mode)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::markerClippingMode(ClippingMode mode)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::edgeClippingMode(ClippingMode mode)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::auxiliaryColor(const ColorValue &color)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::transparency(bool enabled)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::transparentCellColor(bool enabled, const ColorValue &color)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::beginProtectionRegion(int index)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::endProtectionRegion()
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::protectionRegionIndicator(int index, ProtectionRegionMode mode)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::beginCompoundLine()
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::endCompoundLine()
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::beginCompoundTextPath()
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::endCompoundTextPath()
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::generalizedTextPathMode(GeneralizedTextPathMode mode)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::savePrimitiveContext(int name)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::restorePrimitiveContext(int name)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::pickIdentifier(int name)
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::beginFigure()
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::endFigure()
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::newRegion()
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::connectingEdge()
{
    throw std::logic_error("This CGM element is unsupported by the writer");
}

void MetafileWriter::lineRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color)
{
    throw std::logic_error("Bundle representations are unsupported by this writer");
}

void MetafileWriter::markerRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color)
{
    throw std::logic_error("Bundle representations are unsupported by this writer");
}

void MetafileWriter::edgeRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color)
{
    throw std::logic_error("Bundle representations are unsupported by this writer");
}

void MetafileWriter::deviceViewport(Point<int> first, Point<int> second)
{
    throw std::logic_error("Device viewport descriptors are unsupported by this writer");
}

void MetafileWriter::deviceViewportReal(const RealViewportPoint &first, const RealViewportPoint &second)
{
    throw std::logic_error("Device viewport descriptors are unsupported by this writer");
}

void MetafileWriter::deviceViewportSpecificationMode(DeviceViewportMode mode, double scaleFactor)
{
    throw std::logic_error("Device viewport descriptors are unsupported by this writer");
}

void MetafileWriter::deviceViewportMapping(bool forceIsotropic, ViewportHorizontalAlignment horizontal,
        ViewportVerticalAlignment vertical)
{
    throw std::logic_error("Device viewport descriptors are unsupported by this writer");
}

void MetafileWriter::generalizedDrawingPrimitive(int identifier, const std::vector<Point<int>> &points,
        std::string_view record)
{
    throw std::logic_error("Generalized drawing primitives are unsupported by this writer");
}

void MetafileWriter::generalizedDrawingPrimitiveReal(int identifier, const std::vector<RealVdcPoint> &points,
        std::string_view record)
{
    throw std::logic_error("Generalized drawing primitives are unsupported by this writer");
}

std::string MetafileWriter::encodeStructuredDataRecord(const StructuredDataRecord &record) const
{
    throw std::logic_error("Structured data record encoding is not supported");
}

void MetafileWriter::escape(int identifier, std::string_view record)
{
    throw std::logic_error("External records are unsupported by this writer");
}

void MetafileWriter::message(MessageAction action, std::string_view text)
{
    throw std::logic_error("External records are unsupported by this writer");
}

void MetafileWriter::applicationData(int identifier, std::string_view record)
{
    throw std::logic_error("External records are unsupported by this writer");
}

void MetafileWriter::circularArcCenter(Point<int> center, Point<int> startVector, Point<int> endVector,
        int radius, std::optional<ArcClosure> closure)
{
    throw std::logic_error("Arcs are unsupported by this writer");
}

void MetafileWriter::ellipticalArc(Point<int> center, Point<int> firstAxis, Point<int> secondAxis,
        Point<int> startVector, Point<int> endVector, std::optional<ArcClosure> closure)
{
    throw std::logic_error("Arcs are unsupported by this writer");
}

void MetafileWriter::circularArcThreePointReal(const RealVdcPoint & start, const RealVdcPoint & intermediate, const RealVdcPoint & end,
        std::optional<ArcClosure> closure)
{
    throw std::logic_error("Arcs are unsupported by this writer");
}

void MetafileWriter::circularArcCenterReal(const RealVdcPoint & center, const RealVdcPoint & startVector, const RealVdcPoint & endVector,
        const RealVdcCoordinate &radius, std::optional<ArcClosure> closure)
{
    throw std::logic_error("Arcs are unsupported by this writer");
}

void MetafileWriter::ellipticalArcReal(const RealVdcPoint & center, const RealVdcPoint & firstAxis, const RealVdcPoint & secondAxis,
        const RealVdcPoint & startVector, const RealVdcPoint & endVector, std::optional<ArcClosure> closure)
{
    throw std::logic_error("Arcs are unsupported by this writer");
}

void MetafileWriter::rectangle(Point<int> first, Point<int> second)
{
    throw std::logic_error("This VDC primitive is unsupported by this writer");
}

void MetafileWriter::rectangleReal(const RealVdcPoint &first, const RealVdcPoint &second)
{
    throw std::logic_error("This VDC primitive is unsupported by this writer");
}

void MetafileWriter::circle(Point<int> center, int radius)
{
    throw std::logic_error("This VDC primitive is unsupported by this writer");
}

void MetafileWriter::circleReal(const RealVdcPoint &center, const RealVdcCoordinate &radius)
{
    throw std::logic_error("This VDC primitive is unsupported by this writer");
}

void MetafileWriter::ellipse(Point<int> center, Point<int> firstAxis, Point<int> secondAxis)
{
    throw std::logic_error("This VDC primitive is unsupported by this writer");
}

void MetafileWriter::ellipseReal(const RealVdcPoint &center, const RealVdcPoint &firstAxis, const RealVdcPoint &secondAxis)
{
    throw std::logic_error("This VDC primitive is unsupported by this writer");
}

void MetafileWriter::aspectSourceFlags(const std::vector<AspectSourceFlag> &flags)
{
    throw std::logic_error("Aspect source flags are unsupported by this writer");
}

void MetafileWriter::patternTable(int index, const ColorGrid &grid)
{
    throw std::logic_error("Pattern tables are unsupported by this writer");
}

void MetafileWriter::lineColor(ColorValue color)
{
    throw std::logic_error("Typed colour operands are unsupported by this writer");
}

void MetafileWriter::markerColor(ColorValue color)
{
    throw std::logic_error("Typed colour operands are unsupported by this writer");
}

void MetafileWriter::textColor(ColorValue color)
{
    throw std::logic_error("Typed colour operands are unsupported by this writer");
}

void MetafileWriter::fillColor(ColorValue color)
{
    throw std::logic_error("Typed colour operands are unsupported by this writer");
}

void MetafileWriter::colorTable(ColorIndex startIndex, const std::vector<DirectColor> &colors)
{
    throw std::logic_error("Raw colour tables are unsupported by this writer");
}

void MetafileWriter::metafileDefaultsReplacement(const std::function<void(MetafileWriter &)> &write)
{
    throw std::logic_error("Metafile default replacement is unsupported by this writer");
}

std::unique_ptr<MetafileWriter> create(std::ostream &stream, Iso2022ClearText coding)
{
    validateIso2022FinalByte(coding.finalByte);
    return std::make_unique<ClearTextMetafileWriter>(stream, coding.finalByte);
}

std::unique_ptr<MetafileWriter> create(std::ostream &stream, Encoding enc)
{
    if (enc == Encoding::Binary)
    {
        return std::make_unique<BinaryMetafileWriter>(stream);
    }
    if (enc == Encoding::ClearText)
    {
        return std::make_unique<ClearTextMetafileWriter>(stream);
    }

    throw std::runtime_error("Unsupported encoding");
}

}        // namespace cgm
