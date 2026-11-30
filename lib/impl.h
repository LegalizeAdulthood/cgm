#pragma once

#include <cgm/cgm.h>

#include <algorithm>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <type_traits>

#define MAX_COLOR 1256  /* maximum number of predefined colors */

#define cprec		    8		    /* bits used for color precision */
#define max_colors	    (01<<cprec)	    /* number of addressable colors */

#define max_pbuffer	    512		    /* number of points in buffer */

#define max_std_linetype    4		    /* number of std. linetypes */
#define max_std_markertype  5		    /* number of std. markertypes */
#define max_std_textfont    32		    /* number of std. textfonts */

#define max_coord	    32767	    /* max value of vdc coordinates */



#define cgmt_recl	    78
#define max_buffer	    500

#define byte_size	    8
#define byte_mask	    255

#define max_long	    10240	    /* longest partition of command 
					       data (even) */
#define hdr_long	    4		    /* 4 bytes for the command header */
#define hdr_short	    2		    /* a short command header length */
#define max_short	    30		    /* short form data length */


/* attributes */

enum 	vdc_enum    {vdc_int, vdc_real};
enum	cs_enum	    {indexed_color_mode, direct_color_mode};
enum 	spec_enum   {absolute, scaled}; 
enum 	bool_enum   {off, on};
enum 	line_enum   {solid_l = 1, dash, dot_l, dash_dot, dash_d_d};
enum 	txt_enum    {string, character, stroke};
enum	path_enum   {right, left, up, down};
enum	hor_align   {normal_h, left_h, center_h, right_h, cont_h };
enum	ver_align   {normal_v, top_v, cap_v, half_v, base_v, bottom_v, cont_v };
enum 	is_enum	    {hollow, solid_i, pattern, hatch, empty};

/* used cgm functions */

enum enum_cgm_fun {
    begin, end, bp, bpage, epage, mfversion, mfdescrip, vdctype, intprec,
    realprec, indexprec, colprec, cindprec, cvextent, maxcind, mfellist,
    fontlist, cannounce, scalmode, colselmode, lwsmode, msmode, vdcextent,
    backcol, vdcintprec, cliprect, clipindic, pline, pmarker, text, pgon,
    ltype, lwidth, lcolour, mtype, msize, mcolour, tfindex, tprec, cexpfac,
    cspace, tcolour, cheight, corient, tpath, talign, intstyle, fillcolour,
    hindex, pindex, coltab, carray };


/* class 0, delimiter elements */

enum cgm_class_0 {
    No_Op = 0, B_Mf, E_Mf, B_Pic, B_Pic_Body, E_Pic, B_Seg, E_Seg, B_Figure, E_Figure, B_ProtRegion = 13, E_ProtRegion,
    B_CompoundLine, E_CompoundLine, B_CompoundTextPath, E_CompoundTextPath, B_TileArray, E_TileArray, B_Application, B_ApplicationBody, E_Application };


/* class 1, metafile descriptor elements */

enum cgm_class_1 {
    MfVersion = 1, MfDescrip, vdcType, IntPrec, RealPrec, IndexPrec, ColPrec, 
    CIndPrec, MaxCInd, CVExtent, MfElList, MfDefRep, FontList, CharList, 
    CharAnnounce, NamePrec, MaxVdcExt, SegPriExt, ColorModelId, ColorCalibrationId, FontPropertiesId, GlyphMappingId, SymbolLibraryListId, PictureDirectoryId };


/* class 2, page descriptor elements */

enum cgm_class_2 {
    ScalMode = 1, ColSelMode, LWidSpecMode, MarkSizSpecMode, EdWidSpecMode, 
    vdcExtent, BackCol, DevVP, DevVPMode, DevVPMap, LRep, MRep, TRep, FRep, ERep, InteriorModeId, LineEdgeTypeDef, HatchStyleDef, GeoPatternDef, ApplicationDirectoryId };


/* class 3, control elements */

enum cgm_class_3 {
    vdcIntPrec = 1, vdcRPrec, AuxCol, Transp, ClipRect, ClipIndic, LineClipMode, MarkerClipMode, EdgeClipMode, NewRegion, SavePrimCtx, RestorePrimCtx, ProtRegion = 17, GenTextMode, MitreLimitId, TranspCellColor };


/* class 4, graphical primitives */

enum cgm_class_4 {
    PolyLine = 1, Dis_Poly, PolyMarker, Text, Rex_Text, App_Text, C_Polygon, 
    Poly_Set, Cell_Array, Gen_D_Prim, C_Rectangle, Cgm_Circle, Circ_3, 
    Circ_3_Close, Circ_Centre, Circ_C_Close, C_Ellipse, Ellip_Arc,
    El_Arc_Close, Circ_C_Reversed, ConnectingEdge, HyperbolicArcId, ParabolicArcId, NubId, NurbId, PolyBezierId, PolySymbolId, BitonalTileId, TileId };


/* class 5, attribute elements */

enum cgm_class_5 { 
    LBIndex = 1,  LType,  LWidth,  LColour,  MBIndex,  MType,  MSize,  MColour,
    TBIndex, TFIndex, TPrec, CExpFac,  CSpace, TColour, CHeight,  COrient,  
    TPath, TAlign, CSetIndex, AltCSetIndex, FillBIndex, IntStyle, FillColour,
    HatchIndex,  PatIndex, EdBIndex, EType, EdWidth, EdColour, EdVis, FillRef,
    PatTab,  PatSize, ColTab,  AspsFlags, PickId, LCap, LJoin, LTypeCont, LTypeOffset,
    TextScore, RestrictedTextTypeId, InterpInterior, ECap, EJoin, ETypeCont, ETypeOffset, SymbolLibIndex, SymbolColorId, SymbolSizeId, SymbolOrientationId };


/* class 6, escape element */

enum cgm_class_6 {
    C_Escape = 1 };


/* class 7, external elements */

enum cgm_class_7 {
    Message = 1, Ap_Data };


/* metafile elements */
extern const char *const cgmt_delim[];

/* metafile descriptors */
extern const char *const cgmt_mfdesc[];

/* page descriptors */
extern const char *const cgmt_pdesc[];

/* control elements */
extern const char *const cgmt_control[];

/* graphical primitives */
extern const char *const cgmt_gprim[];

/* attribute elements */
extern const char *const cgmt_attr[];

/* escape element */
extern const char *const cgmt_escape[];

/* external elements */
extern const char *const cgmt_external[];

extern const char *const *const cgmt_cptr[10];

/* used metafile elements */
extern const std::vector<cgm::ElementId> element_list;
const char *clearTextElementName(cgm::ElementId element);
std::optional<cgm::ElementId> clearTextElementId(std::string_view uppercaseName);
int minimumElementListVersion(const std::vector<cgm::MetafileElementEntry> &entries);
std::optional<cgm::MetafileElementSet> metafileElementSet(std::int64_t code);
std::optional<cgm::MetafileElementSet> clearTextMetafileElementSet(std::string_view uppercaseName);
const char *clearTextMetafileElementSetName(cgm::MetafileElementSet set);
inline constexpr std::uint32_t defaultMaximumColorIndex = 63;
bool isMetafileDefaultElement(int elementClass, int elementId);
extern const char *const characterSetTypeNames[5];
void validateCharacterSetList(const std::vector<cgm::CharacterSetDesignator> &sets);
void validateCharacterCoding(cgm::CharCodeAnnouncer value);
extern const int aspectAttributeIds[18];
void validateAspectSourceFlags(const std::vector<cgm::AspectSourceFlag> &flags);
void validateDisjointPointCount(std::size_t count);
const char *polygonEdgeName(cgm::PolygonEdge edge);
void validatePolygonVertexCount(std::size_t count);
void validateMessageAction(cgm::MessageAction action);
bool isVersionTwoPictureDescriptor(int elementId);
const char *viewportModeName(cgm::DeviceViewportMode mode);
const char *viewportHorizontalName(cgm::ViewportHorizontalAlignment horizontal);
const char *viewportVerticalName(cgm::ViewportVerticalAlignment vertical);
enum class SegmentScope { MetafileDescriptor, PictureDescriptor, PictureBody };

struct SegmentState
{
    std::optional<std::int64_t> active;
    std::set<std::int64_t> globalNames;
    std::map<std::int64_t, SegmentScope> localNames;

    bool contains(std::int64_t name) const;
    bool definedInPictureBody(std::int64_t name) const;
    void begin(std::int64_t name, SegmentScope scope);
    bool allowsAttribute(int id, std::int64_t name) const;
    void advance(int elementClass, int id);
    bool attributesOpen = false;
    unsigned int seenAttributes = 0;
};

enum class PrimitiveScope { None, Figure, ProtectionRegion, CompoundLine, CompoundTextPath, TileArray };
bool isPrimitiveScopeDelimiter(int id);
bool allowsPrimitiveScope(PrimitiveScope scope, int elementClass, int id);
PrimitiveScope nextPrimitiveScope(PrimitiveScope scope, int elementClass, int id);
int maximumInteriorStyle(int version);
const char *interiorStyleName(cgm::InteriorStyle style, int version);
std::size_t interpolationGeometrySize(cgm::InterpolationStyle style);
std::size_t interpolationColorCount(cgm::InterpolationStyle style, std::size_t stages);
double realValue(const cgm::RealOperand &value);
bool validInterpolationStages(cgm::InterpolationStyle style, const std::vector<cgm::RealOperand> &stages);

template<typename... Operands>
bool validInterpolationGeometry(const std::vector<std::variant<Operands...>> &geometry)
{
    const auto number = [](const std::variant<Operands...> &value) {
        return std::visit([](auto operand) -> double {
            if constexpr (std::is_same_v<decltype(operand), cgm::FixedPointReal>)
                return realValue(cgm::RealOperand{operand});
            else
                return static_cast<double>(operand);
        }, value);
    };
    const double x = number(geometry[0]);
    const double y = number(geometry[1]);
    if (x == 0 && y == 0)
        return false;
    if (geometry.size() == 2)
        return true;
    const double nextX = number(geometry[2]);
    const double nextY = number(geometry[3]);
    return (nextX != 0 || nextY != 0) && (nextX != x || nextY != y);
}

bool positiveVdc(const cgm::NumericOperand &operand);
cgm::VdcPoint vdcPair(const cgm::NumericOperand &first, const cgm::NumericOperand &second);
bool validSymbolOrientation(const cgm::VdcPoint &up, const cgm::VdcPoint &base);
struct TileColorFormat
{
    unsigned componentWidth;
    unsigned components;
    std::uint32_t maximumValue;
};

constexpr bool isRegisteredTileCompression(cgm::TileCompression compression)
{
    return static_cast<int>(compression) > static_cast<int>(cgm::TileCompression::RunLength);
}

std::size_t validateTilePayload(const cgm::TilePayload &payload, const cgm::TileArrayDefinition &array,
    const TileColorFormat &format, unsigned alignment);
int componentBitWidth(std::uint32_t limit);
constexpr int ApplicationAttributeId = 1;
constexpr unsigned char iso2022Escape = 0x1b;
constexpr unsigned char iso2022Return = '@';
void validateIso2022FinalByte(std::uint8_t finalByte);
bool isApplicationElement(int elementClass, int id);

struct ApplicationFrame
{
    std::string identifier;
    cgm::ApplicationInheritance inheritance;
    bool inBody = false;
    bool spansText = false;
    bool hasSubstring = false;
};

class ApplicationScopes
{
public:
    bool canBegin(std::string_view identifier, std::string_view type, cgm::ApplicationInheritance inheritance) const;
    bool allows(int elementClass, int id, bool pictureBody, bool segment,
        bool primitiveOpen, bool textOpen) const;
    void begin(std::string_view identifier, std::string_view type, cgm::ApplicationInheritance inheritance, bool spansText);
    void nextPicture();
    void advance(int elementClass, int id);
    void end();
    bool finalAppendAllowed() const;
    bool hasContextIndependentFrame() const;
    const ApplicationFrame &current() const;

private:
    struct Definition
    {
        std::string type;
        cgm::ApplicationInheritance inheritance;
        std::size_t picture;
    };
    std::map<std::string, Definition, std::less<>> m_definitions;
    std::vector<ApplicationFrame> m_frames;
    std::size_t m_picture = 0;
};

template<typename State>
class ApplicationContexts
{
public:
    void startPicture(const State &state)
    {
        m_pictureStart = state;
        m_saved.clear();
    }

    void begin(const ApplicationFrame &frame, State &state)
    {
        if (frame.inheritance != cgm::ApplicationInheritance::ApplicationStructure)
            return;
        m_outer.push_back(state);
        const auto found = m_saved.find(frame.identifier);
        state = found == m_saved.end() ? m_pictureStart : found->second;
    }

    void end(const ApplicationFrame &frame, State &state)
    {
        if (frame.inheritance != cgm::ApplicationInheritance::ApplicationStructure)
            return;
        m_saved.insert_or_assign(frame.identifier, state);
        state = m_outer.back();
        m_outer.pop_back();
    }

private:
    State m_pictureStart{};
    std::vector<State> m_outer;
    std::map<std::string, State, std::less<>> m_saved;
};

bool validTileArray(const cgm::TileArrayDefinition &definition);
std::uint64_t tileArrayCount(const cgm::TileArrayDefinition &definition);
bool isTileElement(int elementClass, int id);
bool validSpline(const cgm::SplineCurve &curve, bool rational, const std::vector<cgm::RealOperand> &weights);
bool validBezier(cgm::BezierContinuity continuity, std::size_t points);
bool validConicPoints(std::initializer_list<cgm::VdcPoint> points);
bool distinctVdcPoints(const cgm::VdcPoint &first, const cgm::VdcPoint &second);
void validateHatchDefinition(int index, cgm::HatchStyle style, const std::vector<int> &gaps,
    const std::vector<int> &lineTypes);
constexpr std::size_t maxSdrDepth = 32;
constexpr std::size_t maxSdrBytes = 16 * 1024 * 1024;
std::string quotedSdrString(std::string_view value, char quote);

template<typename WriteBytes>
void writeBinaryStringPayload(std::string_view value, WriteBytes write)
{
    const char count = static_cast<char>(std::min(value.size(), std::size_t{255}));
    write(std::string_view(&count, 1));
    if (value.size() < 255)
    {
        write(value);
        return;
    }
    while (!value.empty())
    {
        const std::size_t chunk = std::min(value.size(), static_cast<std::size_t>(max_long));
        const int flag = value.size() > chunk ? 0x8000 : 0;
        const char header[]{static_cast<char>((flag | chunk) >> 8), static_cast<char>(chunk & 0xff)};
        write(std::string_view(header, 2));
        write(value.substr(0, chunk));
        value.remove_prefix(chunk);
    }
}

bool validFontProperty(const cgm::FontProperty &property, std::size_t fontCount);
bool validGlyphMapping(const cgm::GlyphMapping &mapping, std::size_t characterSetCount);
std::string decimalGlyphCode(const std::vector<std::uint8_t> &bytes);
std::vector<std::uint8_t> glyphCodeBytes(std::string_view number, std::size_t width);
int directoryLocationWidth(cgm::DirectoryLocationType type);
std::uint32_t directoryLocationLimit(cgm::DirectoryLocationType type);
void validatePictureDirectory(cgm::DirectoryLocationType type, const std::vector<cgm::PictureDirectoryEntry> &entries);
bool validColorCalibration(const cgm::ColorCalibration &calibration, cgm::ColorModel model);
bool colorExtentUsesComponents(cgm::ColorModel model);
std::size_t directColorComponentCount(cgm::ColorModel model);
bool isAdvancedStrokeAttribute(int id);
bool validStrokeReal(int id, const cgm::RealOperand &value);
int scopeElementVersion(int elementClass, int id);
enum SegmentElement { CopySeg = 1, InhFilter, ClipInh, SegTran, SegHigl, SegDispPri, SegPickPri };
const char *inheritanceSelectorName(cgm::InheritanceSelector selector);
std::optional<cgm::InheritanceSelector> inheritanceSelector(std::string_view token);
void validateInheritanceFilter(const std::vector<cgm::InheritanceSelector> &selectors, cgm::InheritanceSource source);
void validateClipInheritance(cgm::ClipInheritance value);
bool allowsTextContinuation(int elementClass, int elementId);
void validateTextFlag(cgm::TextFlag flag);
bool equalVdc(const cgm::RealVdcCoordinate &a, const cgm::RealVdcCoordinate &b);

template<typename Coordinate>
bool equalVdcPoint(const cgm::Point<Coordinate> &a, const cgm::Point<Coordinate> &b)
{
    if constexpr (std::is_same_v<Coordinate, cgm::RealVdcCoordinate>)
        return equalVdc(a.x, b.x) && equalVdc(a.y, b.y);
    else
        return a.x == b.x && a.y == b.y;
}

template<typename Coordinate>
bool distinctEllipsePoints(const cgm::Point<Coordinate> &center,
    const cgm::Point<Coordinate> &firstAxis, const cgm::Point<Coordinate> &secondAxis)
{
    return !equalVdcPoint(center, firstAxis) && !equalVdcPoint(center, secondAxis)
        && !equalVdcPoint(firstAxis, secondAxis);
}

const char *arcClosureName(cgm::ArcClosure closure);

template<typename Coordinate>
bool nonzeroArcVectors(const cgm::Point<Coordinate> &start, const cgm::Point<Coordinate> &end)
{
    const cgm::Point<Coordinate> zero{};
    return !equalVdcPoint(start, zero) && !equalVdcPoint(end, zero);
}

bool isNegativeVdc(const cgm::RealVdcCoordinate &coordinate);
bool isSizeSpecificationModeElement(int elementId);
bool supportsSizeSpecificationMode(cgm::SpecificationMode mode, int version);
bool isSupportedBinaryIntegerWidth(std::int64_t width);
bool isSupportedBinaryVdcIntegerWidth(std::int64_t width);
bool isSupportedBinaryRealPrecision(cgm::RealPrecision representation,
    std::int64_t exponentOrWholeWidth, std::int64_t fractionWidth);
