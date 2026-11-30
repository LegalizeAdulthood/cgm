#pragma once

#include "stream.h"

namespace cgm
{

class ClearTextMetafileWriter : public MetafileStreamWriter
{
public:
    explicit ClearTextMetafileWriter(std::ostream &stream, std::optional<std::uint8_t> iso2022Final = std::nullopt);
    explicit ClearTextMetafileWriter(int fd);

    void beginMetafile(std::string_view identifier) override;
    void endMetafile() override;
    void beginPicture(std::string_view identifier) override;
    void segmentTransformation(int name, const SegmentTransform &transform) override;
    void segmentHighlighting(int name, bool highlighted) override;
    void segmentDisplayPriority(int name, int priority) override;
    void segmentPickPriority(int name, int priority) override;
    void copySegment(int name, const SegmentTransform &transform, bool applySegmentTransform) override;
    void inheritanceFilter(const std::vector<InheritanceSelector> &selectors, InheritanceSource source) override;
    void clipInheritance(ClipInheritance value) override;
    void beginSegment(int name) override;
    void endSegment() override;
    void namePrecisionBinary(int width) override;
    void namePrecisionClearText(int minimum, int maximum) override;
    void segmentPriorityExtent(int minimum, int maximum) override;
    void lineClippingMode(ClippingMode mode) override;
    void markerClippingMode(ClippingMode mode) override;
    void edgeClippingMode(ClippingMode mode) override;
    void auxiliaryColor(const ColorValue &color) override;
    void transparency(bool enabled) override;
    void transparentCellColor(bool enabled, const ColorValue &color) override;
    void beginProtectionRegion(int index) override;
    void endProtectionRegion() override;
    void protectionRegionIndicator(int index, ProtectionRegionMode mode) override;
    void beginCompoundLine() override;
    void endCompoundLine() override;
    void beginCompoundTextPath() override;
    void endCompoundTextPath() override;
    void generalizedTextPathMode(GeneralizedTextPathMode mode) override;
    void savePrimitiveContext(int name) override;
    void restorePrimitiveContext(int name) override;
    void pickIdentifier(int name) override;
    void beginFigure() override;
    void endFigure() override;
    void newRegion() override;
    void connectingEdge() override;
    void beginPictureBody() override;
    void endPicture() override;
    void metafileVersion(int value) override;
    void metafileDescription(std::string_view value) override;
    void vdcType(VdcType type) override;
    void intPrecisionClearText(int min, int max) override;
    void intPrecisionBinary(int value) override;
    void realPrecisionClearText(float minReal, float maxReal, int digits) override;
    void realPrecisionBinary(RealPrecision prec, int expWidth, int mantWidth) override;
    void indexPrecisionClearText(int min, int max) override;
    void indexPrecisionBinary(int value) override;
    void colorPrecisionClearText(int max) override;
    void colorPrecisionClearText(std::uint32_t max) override;
    void colorPrecisionBinary(int value) override;
    void colorIndexPrecisionClearText(int max) override;
    void colorIndexPrecisionClearText(std::uint32_t max) override;
    void colorIndexPrecisionBinary(int value) override;
    void maximumColorIndex(int max) override;
    void maximumColorIndex(ColorIndex max) override;
    void colorValueExtent(int redMin, int redMax, int greenMin, int greenMax, int blueMin, int blueMax) override;
    void maximumVdcExtent(const VdcPoint &first, const VdcPoint &second) override;
    void pictureDirectory(DirectoryLocationType type, const std::vector<PictureDirectoryEntry> &entries) override;
    void colorCalibration(const ColorCalibration &calibration) override;
    void colorModel(ColorModel model) override;
    void colorValueExtent(const std::array<ColorScaleOffset, 3> &components) override;
    void colorValueExtent(DirectColor minimum, DirectColor maximum) override;
    void metafileElementList() override;
    void metafileElementList(const std::vector<ElementId> &elements) override;
    void metafileElementListEntries(const std::vector<MetafileElementEntry> &entries) override;
    void metafileDefaultsReplacement(const std::function<void(MetafileWriter &)> &write) override;
    void fontList(std::vector<std::string> const &fonts) override;
    void fontProperties(const std::vector<FontProperty> &properties) override;
    void glyphMapping(const GlyphMapping &mapping) override;
    void characterSetList(const std::vector<CharacterSetDesignator> &sets) override;
    void characterSetIndex(int index) override;
    void alternateCharacterSetIndex(int index) override;
    void characterCodingAnnouncer(CharCodeAnnouncer value) override;
    void textRepresentation(int index, int fontIndex, TextPrecision precision, const RealOperand &expansion,
        const RealOperand &spacing, const ColorValue &color) override;
    void fillRepresentation(int index, InteriorStyle style, const ColorValue &color, int hatchIndex, int patternIndex) override;
    void lineRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color) override;
    void markerRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color) override;
    void edgeRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color) override;
    void deviceViewport(Point<int> first, Point<int> second) override;
    void deviceViewportReal(const RealViewportPoint &first, const RealViewportPoint &second) override;
    void deviceViewportSpecificationMode(DeviceViewportMode mode, double scaleFactor) override;
    void deviceViewportMapping(bool forceIsotropic, ViewportHorizontalAlignment horizontal,
        ViewportVerticalAlignment vertical) override;
    void scalingMode(ScalingMode mode, float value) override;
    void colorSelectionMode(ColorMode mode) override;
    void lineWidthSpecificationMode(SpecificationMode mode) override;
    void markerSizeSpecificationMode(SpecificationMode mode) override;
    void edgeWidthSpecificationMode(SpecificationMode mode) override;
    void vdcExtent(int llx, int lly, int urx, int ury) override;
    void vdcExtentReal(const RealVdcPoint &first, const RealVdcPoint &second) override;
    void backgroundColor(int red, int green, int blue) override;
    void backgroundColor(DirectColor color) override;
    void vdcIntegerPrecisionClearText(int min, int max) override;
    void vdcRealPrecisionClearText(double minimum, double maximum, int digits) override;
    void vdcIntegerPrecisionBinary(int value) override;
    void clipRectangle(int llx, int lly, int urx, int ury) override;
    void clipRectangleReal(const RealVdcPoint &first, const RealVdcPoint &second) override;
    void clipIndicator(bool enabled) override;
    void polyline(const std::vector<Point<int>> &points) override;
    void polylineReal(const std::vector<RealVdcPoint> &points) override;
    void polymarker(const std::vector<Point<int>> &points) override;
    void polymarkerReal(const std::vector<RealVdcPoint> &points) override;
    void text(Point<int> point, TextFlag flag, std::string_view text) override;
    void restrictedText(int width, int height, Point<int> position, TextFlag flag, std::string_view text) override;
    void restrictedTextReal(const RealVdcCoordinate &width, const RealVdcCoordinate &height,
        const RealVdcPoint &position, TextFlag flag, std::string_view text) override;
    void appendText(TextFlag flag, std::string_view text) override;
    void textReal(const RealVdcPoint &point, TextFlag flag, std::string_view text) override;
    void polygon(const std::vector<Point<int>> &points) override;
    void disjointPolyline(const std::vector<Point<int>> &endpoints) override;
    void disjointPolylineReal(const std::vector<RealVdcPoint> &endpoints) override;
    void polygonSet(const std::vector<PolygonVertex<int>> &vertices) override;
    void polygonSetReal(const std::vector<PolygonVertex<RealVdcCoordinate>> &vertices) override;
    void polylineIncremental(const IncrementalList<Point<int>> &list) override;
    void polylineIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list) override;
    void disjointPolylineIncremental(const IncrementalList<Point<int>> &list) override;
    void disjointPolylineIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list) override;
    void polymarkerIncremental(const IncrementalList<Point<int>> &list) override;
    void polymarkerIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list) override;
    void polygonIncremental(const IncrementalList<Point<int>> &list) override;
    void polygonIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list) override;
    void polygonSetIncremental(const IncrementalList<PolygonVertex<int>> &list) override;
    void polygonSetIncrementalReal(const IncrementalList<PolygonVertex<RealVdcCoordinate>> &list) override;
    void circularArcThreePoint(Point<int> start, Point<int> intermediate, Point<int> end,
        std::optional<ArcClosure> closure) override;
    void circularArcCenterReversed(Point<int> center, Point<int> startVector, Point<int> endVector, int radius) override;
    void circularArcCenterReversedReal(const RealVdcPoint &center, const RealVdcPoint &startVector,
        const RealVdcPoint &endVector, const RealVdcCoordinate &radius) override;
    void generalizedDrawingPrimitive(int identifier, const std::vector<Point<int>> &points,
        std::string_view record) override;
    void generalizedDrawingPrimitiveReal(int identifier, const std::vector<RealVdcPoint> &points,
        std::string_view record) override;
    std::string encodeStructuredDataRecord(const StructuredDataRecord &record) const override;
    void escape(int identifier, std::string_view record) override;
    void message(MessageAction action, std::string_view text) override;
    void applicationData(int identifier, std::string_view record) override;
    void circularArcCenter(Point<int> center, Point<int> startVector, Point<int> endVector,
        int radius, std::optional<ArcClosure> closure) override;
    void ellipticalArc(Point<int> center, Point<int> firstAxis, Point<int> secondAxis,
        Point<int> startVector, Point<int> endVector, std::optional<ArcClosure> closure) override;
    void circularArcThreePointReal(const RealVdcPoint & start, const RealVdcPoint & intermediate, const RealVdcPoint & end,
        std::optional<ArcClosure> closure) override;
    void circularArcCenterReal(const RealVdcPoint & center, const RealVdcPoint & startVector, const RealVdcPoint & endVector,
        const RealVdcCoordinate &radius, std::optional<ArcClosure> closure) override;
    void ellipticalArcReal(const RealVdcPoint & center, const RealVdcPoint & firstAxis, const RealVdcPoint & secondAxis,
        const RealVdcPoint & startVector, const RealVdcPoint & endVector, std::optional<ArcClosure> closure) override;
    void hyperbolicArc(const VdcPoint &center, const VdcPoint &transverse,
        const VdcPoint &conjugate, const VdcPoint &startVector, const VdcPoint &endVector) override;
    void parabolicArc(const VdcPoint &tangentIntersection, const VdcPoint &start, const VdcPoint &end) override;
    void nonUniformBSpline(const SplineCurve &curve) override;
    void nonUniformRationalBSpline(const SplineCurve &curve, const std::vector<RealOperand> &weights) override;
    void polyBezier(BezierContinuity continuity, const std::vector<VdcPoint> &points) override;
    void symbolLibraryList(const std::vector<std::string> &libraries) override;
    void symbolLibraryIndex(int index) override;
    void symbolColor(const ColorValue &color) override;
    void symbolSize(SymbolScale scale, const NumericOperand &height, const NumericOperand &width) override;
    void symbolOrientation(const VdcPoint &up, const VdcPoint &base) override;
    void polySymbolIncremental(int index, const IncrementalList<VdcPoint> &positions) override;
    void polySymbol(int index, const std::vector<VdcPoint> &positions) override;
    void beginTileArray(const TileArrayDefinition &definition) override;
    void endTileArray() override;
    void bitonalTile(const BitonalTile &tile) override;
    void tile(const ColorTile &tile) override;
    void beginApplicationStructure(std::string_view identifier, std::string_view type, ApplicationInheritance inheritance) override;
    void applicationStructureAttribute(std::string_view type, const StructuredDataRecord &record) override;
    void beginApplicationStructureBody() override;
    void endApplicationStructure() override;
    void applicationStructureDirectory(DirectoryLocationType type, const std::vector<ApplicationDirectoryEntry> &entries) override;
    void rectangle(Point<int> first, Point<int> second) override;
    void rectangleReal(const RealVdcPoint &first, const RealVdcPoint &second) override;
    void circle(Point<int> center, int radius) override;
    void circleReal(const RealVdcPoint &center, const RealVdcCoordinate &radius) override;
    void ellipse(Point<int> center, Point<int> firstAxis, Point<int> secondAxis) override;
    void ellipseReal(const RealVdcPoint &center, const RealVdcPoint &firstAxis, const RealVdcPoint &secondAxis) override;
    void polygonReal(const std::vector<RealVdcPoint> &points) override;
    void cellArray(Point<int> p, Point<int> q, Point<int> r, const ColorGrid &grid) override;
    void cellArrayRows(Point<int> p, Point<int> q, Point<int> r, const ColorRowGrid &grid) override;
    void cellArrayReal(const RealVdcPoint &p, const RealVdcPoint &q, const RealVdcPoint &r,
        const ColorGrid &grid) override;
    void cellArrayRowsReal(const RealVdcPoint &p, const RealVdcPoint &q, const RealVdcPoint &r,
        const ColorRowGrid &grid) override;
    void cellArray(Point<int> c1, Point<int> c2, Point<int> c3, int colorPrecision, int nx, int ny, const int *colors) override;
    void lineType(int value) override;
    void lineCap(int cap, int dashCap) override;
    void lineJoin(int join) override;
    void lineTypeContinuation(int mode) override;
    void edgeCap(int cap, int dashCap) override;
    void edgeJoin(int join) override;
    void edgeTypeContinuation(int mode) override;
    void lineTypeInitialOffset(const RealOperand &value) override;
    void edgeTypeInitialOffset(const RealOperand &value) override;
    void mitreLimit(const RealOperand &value) override;
    void lineAndEdgeTypeDefinition(int type, const BundleSize &repeatLength, const std::vector<int> &dashes) override;
    void hatchStyleDefinition(int index, HatchStyle style, const std::array<BundleSize, 4> &directions,
        const BundleSize &dutyCycle, const std::vector<int> &gaps, const std::vector<int> &lineTypes) override;
    void geometricPatternDefinition(int index, int segment, const VdcPoint &first, const VdcPoint &second) override;
    void lineWidth(float value) override;
    void edgeWidth(float value) override;
    void lineColor(int value) override;
    void lineColor(ColorValue color) override;
    void markerType(int value) override;
    void markerSize(float value) override;
    void markerColor(int value) override;
    void markerColor(ColorValue color) override;
    void textFontIndex(int value) override;
    void textPrecision(TextPrecision value) override;
    void charExpansion(float value) override;
    void charSpacing(float value) override;
    void textColor(int index) override;
    void textColor(ColorValue color) override;
    void charHeight(int value) override;
    void charHeightReal(const RealVdcCoordinate &value) override;
    void charOrientation(int upX, int upY, int baseX, int baseY) override;
    void charOrientationReal(const RealVdcPoint &up, const RealVdcPoint &base) override;
    void textPath(TextPath value) override;
    void textAlignment(HorizAlign horiz, VertAlign vert, float contHoriz, float contVert) override;
    void aspectSourceFlags(const std::vector<AspectSourceFlag> &flags) override;
    void interiorStyleSpecificationMode(SpecificationMode mode) override;
    void interpolatedInterior(InterpolationStyle style, const std::vector<BundleSize> &geometry,
        const std::vector<RealOperand> &stages, const std::vector<ColorValue> &colors) override;
    void textScoreType(const std::vector<TextScoreFlag> &scores) override;
    void restrictedTextType(int type) override;
    void interiorStyle(InteriorStyle value) override;
    void fillColor(int value) override;
    void fillColor(ColorValue color) override;
    void hatchIndex(int value) override;
    void patternIndex(int value) override;
    void lineBundleIndex(int index) override;
    void markerBundleIndex(int index) override;
    void textBundleIndex(int index) override;
    void fillBundleIndex(int index) override;
    void edgeBundleIndex(int index) override;
    void edgeType(int value) override;
    void edgeColor(ColorValue color) override;
    void edgeVisibility(bool enabled) override;
    void fillReferencePoint(Point<int> point) override;
    void fillReferencePointReal(const RealVdcPoint &point) override;
    void patternSize(Point<int> height, Point<int> width) override;
    void patternSizeReal(const RealVdcPoint &height, const RealVdcPoint &width) override;
    void patternTable(int index, const ColorGrid &grid) override;
    void colorTable(ColorIndex startIndex, const std::vector<DirectColor> &colors) override;
    void colorTable(int startIndex, std::vector<Color> const &colors) override;

private:
    std::uint32_t rasterColorLimit(std::uint32_t localPrecision) const;
    void validateRasterGrid(const ColorGrid &grid) const;
    void validateRasterRows(const ColorRowGrid &grid) const;
    void writeRasterDimensions(int columns, int rows, std::uint32_t localPrecision);
    void writeRasterRow(const ColorValue *cells, std::size_t count, bool grouped);
    using CellOriginTokens = std::array<std::string, 3>;
    CellOriginTokens cellOriginTokens(Point<int> p, Point<int> q, Point<int> r) const;
    CellOriginTokens cellOriginTokens(const RealVdcPoint &p, const RealVdcPoint &q, const RealVdcPoint &r) const;
    void writeCellOrigins(const CellOriginTokens &origins);
    void writeFlatRaster(const ColorGrid &grid);
    void writeFlatCellArray(const CellOriginTokens &origins, const ColorGrid &grid);
    void writeGroupedCellArray(const CellOriginTokens &origins, const ColorRowGrid &grid);
    void writeIndexAttribute(int elementCode, int value);
    void writeBundleIndex(int elementCode, int index);
    void writeBundleRepresentation(int elementCode, SpecificationMode mode, int bundleIndex, int type,
        const BundleSize &size, const ColorValue &color);
    void writeColorOperand(const ColorValue &color);
    void writeColorAttribute(int elementCode, const ColorValue &color);
    void writeDirectColor(DirectColor color);
    std::uint32_t m_colorComponentLimit = 255;
    std::uint32_t m_colorIndexLimit = 127;
    void writeUnsignedColorValue(std::uint32_t value);
    struct VdcRealRange
    {
        double minimum = 0;
        double maximum = 1;
    };
    ApplicationContexts<VdcRealRange> m_applicationVdc;
    VdcRealRange m_vdcRealRange;
    VdcRealRange m_defaultVdcRealRange;

    void finishLine();
    std::optional<std::uint8_t> m_iso2022Final;
    void writeIso2022Escape(std::uint8_t finalByte);
    void appendBufferByte(char value);
    void writeString(std::string_view text);
    void startElement(int elemClass, int elemCode);
    void flushElement();
    void writeQuotedString(std::string_view value);
    void writeSignedInt(int value);
    void writeRealAttribute(int elementCode, float value);
    void writeSizeMode(int elementCode, SpecificationMode mode);
    void writeSizeAttribute(int elementCode, SpecificationMode mode, float value);
    int m_nameMinimum = -32767;
    int m_nameMaximum = 32767;
    void writeSegmentMatrix(int elementCode, int name, const SegmentTransform &transform,
        std::optional<bool> applySegmentTransform);
    void writeStrokeIndexes(int id, int first, std::optional<int> second = std::nullopt);
    void writeStrokeReal(int elementClass, int id, const RealOperand &value);
    std::string formatSizeOperand(SpecificationMode mode, const BundleSize &size, bool allowNegative = false) const;
    void writeSpline(int id, const SplineCurve &curve, const std::vector<RealOperand> &weights);
    void writeSymbols(int index, const std::vector<VdcPoint> &positions, bool incremental);
    void writeTile(int id, const TilePayload &payload, std::uint32_t precision, const BitonalTile *bitonal);
    void writeConic(int id, std::initializer_list<VdcPoint> points);
    std::string formatVdcOperandPoint(const VdcPoint &point) const;
    std::string encodeSdr(const StructuredDataRecord &record, char outerQuote, std::size_t depth) const;
    std::string formatSdrOperand(SdrType type, const SdrValue &value, char quote, std::size_t depth) const;
    void writeClippingMode(int elementCode, ClippingMode mode);
    void writeName(int name);
    void writeIntPoint(int x, int y);
    void writeGdp(int identifier, const std::vector<std::string> &points, std::string_view record);
    void writeTextTail(TextFlag flag, std::string_view text);
    std::string formatVdcPoint(const RealVdcPoint &point) const;
    void startPointList(int elementClass, int elementCode, bool incremental);
    void writeIntegerPoints(int elementClass, int elementCode, const Point<int> *points, std::size_t count,
        bool incremental = false, std::optional<int> radius = std::nullopt,
        std::optional<ArcClosure> closure = std::nullopt);
    void writeRealPoints(int elementClass, int elementCode, const RealVdcPoint *points, std::size_t count,
        bool incremental = false, std::optional<RealVdcCoordinate> radius = std::nullopt,
        std::optional<ArcClosure> closure = std::nullopt);
    void writePolygonSet(const std::vector<PolygonVertex<int>> &vertices, bool incremental);
    void writePolygonSet(const std::vector<PolygonVertex<RealVdcCoordinate>> &vertices, bool incremental);
    std::string formatVdcCoordinate(const RealVdcCoordinate &coordinate) const;
    void resetVdcRealRange();
};

}        // namespace cgm
