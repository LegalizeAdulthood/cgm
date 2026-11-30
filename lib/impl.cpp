#include "impl.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <stdexcept>

/* metafile elements */
const char *const cgmt_delim[] = {
    "", "BegMF", "EndMF", "BegPic", "BegPicBody", "EndPic", "BegSeg", "EndSeg",
    "BegFigure", "EndFigure", "", "", "", "BegProtRegion", "EndProtRegion",
    "BegCompoLine", "EndCompoLine", "BegCompoTextPath", "EndCompoTextPath",
    "BegTileArray", "EndTileArray", "BegAPS", "BegAPSBody", "EndAPS"
};

/* metafile descriptors */
const char *const cgmt_mfdesc[] = {
    "", "MFVersion", "MFDesc", "VDCType", "IntegerPrec", "RealPrec",
    "IndexPrec", "ColrPrec", "ColrIndexPrec", "MaxColrIndex", "ColrValueExt",
    "MFElemList", "BegMFDefaults", "FontList", "CharSetList", "CharCoding",
    "NamePrec", "MaxVDCExt", "SegPriExt", "ColrModel", "ColrCalib",
    "FontProp", "GlyphMap", "SymbolLibList", "PicDir"
};

/* page descriptors */
const char *const cgmt_pdesc[] = {
    "", "ScaleMode", "ColrMode", "LineWidthMode", "MarkerSizeMode",
    "EdgeWidthMode", "VDCExt", "BackColr", "DevVP", "DevVPMode", "DevVPMap",
    "LineRep", "MarkerRep", "TextRep", "FillRep", "EdgeRep", "IntStyleMode",
    "LineEdgeTypeDef", "HatchStyleDef", "GeoPatDef", "APSDir"
};

/* control elements */
const char *const cgmt_control[] = {
    "", "VDCIntegerPrec", "VDCRealPrec", "AuxColr",
    "Transparency", "ClipRect", "Clip", "LineClipMode", "MarkerClipMode",
    "EdgeClipMode", "NewRegion", "SavePrimCont", "ResPrimCont", "", "", "", "",
    "ProtRegion", "GenTextPathMode", "MitreLimit", "TranspCellColr"
};

/* graphical primitives */
const char *const cgmt_gprim[] = {
    "", "Line", "DisjtLine", "Marker", "Text", "RestrText", "ApndText",
    "Polygon", "PolygonSet", "CellArray", "GDP", "Rect", "Circle", "Arc3Pt",
    "Arc3PtClose", "ArcCtr", "ArcCtrClose", "Ellipse", "EllipArc",
    "EllipArcClose", "ArcCtrRev", "ConnEdge", "HyperbArc", "ParabArc",
    "NUB", "NURB", "PolyBezier", "Symbol", "BitonalTile", "Tile"
};

/* attribute elements */
const char *const cgmt_attr[] = {
    "", "LineIndex", "LineType", "LineWidth", "LineColr", "MarkerIndex",
    "MarkerType", "MarkerSize", "MarkerColr", "TextIndex", "TextFontIndex",
    "TextPrec", "CharExpan", "CharSpace", "TextColr", "CharHeight", "CharOri",
    "TextPath", "TextAlign", "CharSetIndex", "AltCharSetIndex", "FillIndex",
    "IntStyle", "FillColr", "HatchIndex", "PatIndex", "EdgeIndex", "EdgeType",
    "EdgeWidth", "EdgeColr", "EdgeVis", "FillRefPt", "PatTable", "PatSize",
    "ColrTable", "ASF", "PickID", "LineCap", "LineJoin", "LineTypeCont",
    "LineTypeInitOffset", "TextScoreType", "RestrTextType", "InterpInt",
    "EdgeCap", "EdgeJoin", "EdgeTypeCont", "EdgeTypeInitOffset",
    "SymbolIndex", "SymbolColr", "SymbolSize", "SymbolOri"
};

/* escape element */
const char *const cgmt_escape[] = {
    "", "Escape"
};

/* external elements */
const char *const cgmt_external[] = {
    "", "Message", "ApplData"
};

static const char *const cgmt_segment[] = {
    "", "CopySeg", "InhFilter", "ClipInh", "SegTran", "SegHighl", "SegDispPri", "SegPickPri"
};

static const char *const cgmt_applicationStructure[] = {
    "", "APSAttr"
};

const char *const *const cgmt_cptr[10] = {
    cgmt_delim, cgmt_mfdesc, cgmt_pdesc, cgmt_control, cgmt_gprim, cgmt_attr,
    cgmt_escape, cgmt_external, cgmt_segment, cgmt_applicationStructure
};

/* used metafile elements */
const std::vector<cgm::ElementId> element_list = {
    {0, B_Mf},
    {0, E_Mf},
    {0, B_Pic},
    {0, B_Pic_Body},
    {0, E_Pic},
    {1, MfVersion},
    {1, MfDescrip},
    {1, vdcType},
    {1, IntPrec},
    {1, RealPrec},
    {1, IndexPrec},
    {1, ColPrec},
    {1, CIndPrec},
    {1, MaxCInd},
    {1, CVExtent},
    {1, MfElList},
    {1, FontList},
    {1, CharAnnounce},
    {2, ScalMode},
    {2, ColSelMode},
    {2, LWidSpecMode},
    {2, MarkSizSpecMode},
    {2, vdcExtent},
    {2, BackCol},
    {3, vdcIntPrec},
    {3, Transp},
    {3, ClipRect},
    {3, ClipIndic},
    {4, PolyLine},
    {4, PolyMarker},
    {4, Text},
    {4, C_Polygon},
    {4, Cell_Array},
    {5, LType},
    {5, LWidth},
    {5, LColour},
    {5, MType},
    {5, MSize},
    {5, MColour},
    {5, TFIndex},
    {5, TPrec},
    {5, CExpFac},
    {5, CSpace},
    {5, TColour},
    {5, CHeight},
    {5, COrient},
    {5, TPath},
    {5, TAlign},
    {5, IntStyle},
    {5, FillColour},
    {5, HatchIndex},
    {5, PatIndex},
    {5, ColTab}
};

namespace
{

const std::size_t classSizes[] = {
    std::size(cgmt_delim), std::size(cgmt_mfdesc), std::size(cgmt_pdesc),
    std::size(cgmt_control), std::size(cgmt_gprim), std::size(cgmt_attr),
    std::size(cgmt_escape), std::size(cgmt_external), std::size(cgmt_segment),
    std::size(cgmt_applicationStructure)
};

// ISO 8632-3 Annex C codes, grouped by their first version in Part 1.
constexpr int lastVersion1Id[] = {5, 15, 7, 6, 19, 35, 1, 2, 0, 0};
constexpr int lastVersion2Id[] = {9, 18, 10, 12, 21, 36, 1, 2, 7, 0};
constexpr int lastVersion3Id[] = {20, 23, 19, 20, 29, 51, 1, 2, 7, 0};

struct StandardElementSet
{
    const char *name;
    int version;
};

constexpr StandardElementSet standardSets[] = {
    {"DRAWINGSET", 1}, {"DRAWINGPLUS", 1}, {"VERSION2", 2}, {"EXTDPRIM", 2},
    {"VERSION2GKSM", 2}, {"VERSION3", 3}, {"VERSION4", 4}
};

const char *elementName(cgm::ElementId element)
{
    const int elementClass = element.elementClass;
    const int id = element.elementId;
    if (elementClass < 0 || elementClass >= static_cast<int>(std::size(classSizes)) || id <= 0
        || static_cast<std::size_t>(id) >= classSizes[elementClass])
        return nullptr;
    const char *name = cgmt_cptr[elementClass][id];
    return *name != '\0' ? name : nullptr;
}

int minimumElementVersion(cgm::ElementId element)
{
    if (element.elementClass == 0 && element.elementId == 0)
        return 1; // Binary NO-OP has no clear-text name.
    if (!elementName(element))
        return 0;
    const int elementClass = element.elementClass;
    const int id = element.elementId;
    if (id <= lastVersion1Id[elementClass])
        return 1;
    if (id <= lastVersion2Id[elementClass])
        return 2;
    return id <= lastVersion3Id[elementClass] ? 3 : 4;
}

}

std::optional<cgm::ElementId> clearTextElementId(std::string_view uppercaseName)
{
    for (int elementClass = 0; elementClass < static_cast<int>(std::size(classSizes)); ++elementClass)
    {
        for (int id = 1; id < static_cast<int>(classSizes[elementClass]); ++id)
        {
            const std::string_view candidate(cgmt_cptr[elementClass][id]);
            if (candidate.empty() || candidate.size() != uppercaseName.size())
                continue;
            std::size_t i = 0;
            for (; i < candidate.size(); ++i)
            {
                const char value = candidate[i];
                const char uppercase = value >= 'a' && value <= 'z' ? value - 'a' + 'A' : value;
                if (uppercase != uppercaseName[i])
                    break;
            }
            if (i == candidate.size())
                return cgm::ElementId{elementClass, id};
        }
    }
    return std::nullopt;
}

std::optional<cgm::MetafileElementSet> metafileElementSet(std::int64_t code)
{
    if (code < 0 || static_cast<std::uint64_t>(code) >= std::size(standardSets))
        return std::nullopt;
    return static_cast<cgm::MetafileElementSet>(code);
}

std::optional<cgm::MetafileElementSet> clearTextMetafileElementSet(std::string_view uppercaseName)
{
    for (std::size_t i = 0; i < std::size(standardSets); ++i)
    {
        if (uppercaseName == standardSets[i].name)
            return static_cast<cgm::MetafileElementSet>(i);
    }
    return std::nullopt;
}

const char *clearTextMetafileElementSetName(cgm::MetafileElementSet set)
{
    const int code = static_cast<int>(set);
    if (!metafileElementSet(code))
        throw std::invalid_argument("Unknown CGM element set");
    return standardSets[code].name;
}

int minimumElementListVersion(const std::vector<cgm::MetafileElementEntry> &entries)
{
    int minimum = 1;
    for (const cgm::MetafileElementEntry &entry : entries)
    {
        int version;
        if (const cgm::ElementId *element = std::get_if<cgm::ElementId>(&entry))
        {
            version = minimumElementVersion(*element);
            if (version == 0)
                return 0;
        }
        else
        {
            const int code = static_cast<int>(std::get<cgm::MetafileElementSet>(entry));
            if (!metafileElementSet(code))
                return 0;
            version = standardSets[code].version;
        }
        minimum = std::max(minimum, version);
    }
    return minimum;
}

bool isMetafileDefaultElement(int elementClass, int elementId)
{
    // These picture descriptors, controls and attributes have metafile defaults.
    return (elementClass == 2 && elementId >= ScalMode && (elementId <= BackCol || isVersionTwoPictureDescriptor(elementId) || (elementId >= InteriorModeId && elementId <= GeoPatternDef)))
        || (elementClass == 3 && ((elementId >= vdcIntPrec && elementId <= EdgeClipMode) || elementId == ProtRegion || elementId == GenTextMode || elementId == MitreLimitId || elementId == TranspCellColor))
        || (elementClass == 5 && ((elementId >= LBIndex && elementId <= PickId) || isAdvancedStrokeAttribute(elementId) || (elementId >= TextScore && elementId <= SymbolOrientationId)))
        || (elementClass == 6 && elementId == C_Escape)
        || (elementClass == 7 && (elementId == Message || elementId == Ap_Data))
        || (elementClass == 8 && (elementId == InhFilter || elementId == ClipInh));
}

const char *const characterSetTypeNames[] = {
    "Std94", "Std96", "Std94Multibyte", "Std96Multibyte", "CompleteCode"
};

void validateCharacterSetList(const std::vector<cgm::CharacterSetDesignator> &sets)
{
    if (sets.empty())
        throw std::invalid_argument("Expected a character set declaration");
    for (const cgm::CharacterSetDesignator &set : sets)
    {
        if (static_cast<std::size_t>(set.type) >= std::size(characterSetTypeNames) || set.designation.empty())
            throw std::invalid_argument("Invalid character set declaration");
    }
}

void validateCharacterCoding(cgm::CharCodeAnnouncer value)
{
    if (value < cgm::CharCodeAnnouncer::Basic7Bit || value > cgm::CharCodeAnnouncer::Extended8Bit)
        throw std::invalid_argument("Invalid character coding announcer");
}

const int aspectAttributeIds[] = {
    LType, LWidth, LColour, MType, MSize, MColour,
    TFIndex, TPrec, CExpFac, CSpace, TColour, IntStyle, FillColour, HatchIndex, PatIndex,
    EType, EdWidth, EdColour
};

void validateAspectSourceFlags(const std::vector<cgm::AspectSourceFlag> &flags)
{
    if (flags.empty() || flags.size() > std::size(aspectAttributeIds))
        throw std::invalid_argument("Invalid number of aspect source flags");
    for (const cgm::AspectSourceFlag &flag : flags)
    {
        const std::size_t aspect = static_cast<std::size_t>(flag.aspect);
        if (aspect >= std::size(aspectAttributeIds)
            || (flag.source != cgm::AspectSource::Individual && flag.source != cgm::AspectSource::Bundled))
            throw std::invalid_argument("Invalid aspect source flag");
    }
}

void validateDisjointPointCount(std::size_t count)
{
    if (count < 2 || count % 2 != 0)
        throw std::invalid_argument("Disjoint polylines require complete endpoint pairs");
}

const char *polygonEdgeName(cgm::PolygonEdge edge)
{
    constexpr const char *names[] = {" Invis", " Vis", " CloseInvis", " CloseVis"};
    const std::size_t index = static_cast<std::size_t>(edge);
    if (index >= std::size(names))
        throw std::invalid_argument("Invalid polygon edge flag");
    return names[index];
}

void validatePolygonVertexCount(std::size_t count)
{
    if (count < 3)
        throw std::invalid_argument("A polygon set requires at least three vertices");
}

void validateMessageAction(cgm::MessageAction action)
{
    if (action != cgm::MessageAction::NoAction && action != cgm::MessageAction::Action)
        throw std::invalid_argument("Invalid message action");
}

bool isVersionTwoPictureDescriptor(int elementId)
{
    return (elementId >= DevVP && elementId <= DevVPMap)
        || (elementId >= LRep && elementId <= ERep);
}

const char *viewportModeName(cgm::DeviceViewportMode mode)
{
    switch (mode)
    {
    case cgm::DeviceViewportMode::Fraction: return " Fraction";
    case cgm::DeviceViewportMode::Millimetres: return " MM";
    case cgm::DeviceViewportMode::PhysicalDeviceCoordinates: return " PhyDevCoord";
    }
    throw std::invalid_argument("Invalid device viewport specification mode");
}

const char *viewportHorizontalName(cgm::ViewportHorizontalAlignment horizontal)
{
    switch (horizontal)
    {
    case cgm::ViewportHorizontalAlignment::Left: return " Left";
    case cgm::ViewportHorizontalAlignment::Center: return " Ctr";
    case cgm::ViewportHorizontalAlignment::Right: return " Right";
    }
    throw std::invalid_argument("Invalid horizontal viewport alignment");
}

const char *viewportVerticalName(cgm::ViewportVerticalAlignment vertical)
{
    switch (vertical)
    {
    case cgm::ViewportVerticalAlignment::Bottom: return " Bottom";
    case cgm::ViewportVerticalAlignment::Center: return " Ctr";
    case cgm::ViewportVerticalAlignment::Top: return " Top";
    }
    throw std::invalid_argument("Invalid vertical viewport alignment");
}

bool SegmentState::contains(std::int64_t name) const
{
    return globalNames.count(name) != 0 || localNames.count(name) != 0;
}

bool SegmentState::definedInPictureBody(std::int64_t name) const
{
    const auto found = localNames.find(name);
    return found != localNames.end() && found->second == SegmentScope::PictureBody;
}

void SegmentState::begin(std::int64_t name, SegmentScope scope)
{
    if (scope == SegmentScope::MetafileDescriptor)
        globalNames.insert(name);
    else
        localNames.emplace(name, scope);
    active = name;
    attributesOpen = true;
    seenAttributes = 0;
}

bool SegmentState::allowsAttribute(int id, std::int64_t name) const
{
    return active == name && attributesOpen && (seenAttributes & (1u << id)) == 0;
}

void SegmentState::advance(int elementClass, int id)
{
    if (!active || (elementClass == 0 && (id == B_Seg || id == No_Op)))
        return;
    if (elementClass == 8 && id >= SegTran && id <= SegPickPri)
        seenAttributes |= 1u << id;
    else
        attributesOpen = false;
}

static constexpr const char *inheritanceNames[] = {
    "LINEINDEX", "LINETYPE", "LINEWIDTH", "LINECOLR", "LINECLIPMODE", "MARKERINDEX",
    "MARKERTYPE", "MARKERSIZE", "MARKERCOLR", "MARKERCLIPMODE", "TEXTINDEX", "TEXTFONTINDEX",
    "TEXTPREC", "CHAREXPAN", "CHARSPACE", "TEXTCOLR", "CHARHEIGHT", "CHARORI",
    "TEXTPATH", "TEXTALIGN", "FILLINDEX", "INTSTYLE", "FILLCOLR", "HATCHINDEX",
    "PATINDEX", "EDGEINDEX", "EDGETYPE", "EDGEWIDTH", "EDGECOLR", "EDGEVIS",
    "EDGECLIPMODE", "FILLREFPT", "PATSIZE", "AUXCOLR", "TRANSPARENCY", "LINEATTR",
    "MARKERATTR", "TEXPRESANDPLACEMATTR", "TEXTPLACEMANDORIATTR", "FILLATTR", "EDGEATTR", "PATATTR",
    "OUTPUTCTRL", "PICKID", "ALLATTRCTRL", "ALLINH", "LINETYPEASF", "LINEWIDTHASF",
    "LINECOLRASF", "MARKERTYPEASF", "MARKERSIZEASF", "MARKERCOLRASF", "TEXTFONTINDEXASF", "TEXTPRECASF",
    "CHAREXPANASF", "CHARSPACEASF", "TEXTCOLRASF", "INTSTYLEASF", "FILLCOLRASF", "HATCHINDEXASF",
    "PATINDEXASF", "EDGETYPEASF", "EDGEWIDTHASF", "EDGECOLRASF", "ALLLINE", "ALLMARKER",
    "ALLTEXT", "ALLFILL", "ALLEDGE", "ALL", "MITRELIMIT", "LINECAP",
    "LINEJOIN", "LINETYPECONT", "LINETYPEINITOFFSET", "TEXTSCORETYPE", "RESTRTEXTTYPE", "INTERPOLATEDINTERIOR",
    "EDGECAP", "EDGEJOIN", "EDGETYPECONT", "EDGETYPEINITOFFSET", "SYMBOLLIBINDEX", "SYMBOLCOLR",
    "SYMBOLSIZE", "SYMBOLORI", "SYMBOLATTR"
};

const char *inheritanceSelectorName(cgm::InheritanceSelector selector)
{
    const std::size_t index = static_cast<std::size_t>(selector);
    if (index >= std::size(inheritanceNames))
        throw std::invalid_argument("Invalid inheritance selector");
    return inheritanceNames[index];
}

std::optional<cgm::InheritanceSelector> inheritanceSelector(std::string_view token)
{
    for (std::size_t i = 0; i < std::size(inheritanceNames); ++i)
    {
        if (token == inheritanceNames[i])
            return static_cast<cgm::InheritanceSelector>(i);
    }
    return std::nullopt;
}

void validateInheritanceFilter(const std::vector<cgm::InheritanceSelector> &selectors, cgm::InheritanceSource source)
{
    if (selectors.empty() || (source != cgm::InheritanceSource::StateList && source != cgm::InheritanceSource::Segment))
        throw std::invalid_argument("Invalid inheritance filter");
    for (cgm::InheritanceSelector selector : selectors)
        inheritanceSelectorName(selector);
}

void validateClipInheritance(cgm::ClipInheritance value)
{
    if (value != cgm::ClipInheritance::StateList && value != cgm::ClipInheritance::Intersection)
        throw std::invalid_argument("Invalid clip inheritance mode");
}

int maximumInteriorStyle(int version)
{
    return version >= 3 ? 6 : 4;
}

const char *interiorStyleName(cgm::InteriorStyle style, int version)
{
    constexpr const char *names[] = {" Hollow", " Solid", " Pat", " Hatch", " Empty", " GeoPat", " Interp"};
    const int ordinal = static_cast<int>(style);
    if (ordinal < 0 || ordinal > maximumInteriorStyle(version))
        throw std::invalid_argument("Invalid interior style for metafile version");
    return names[ordinal];
}

std::size_t interpolationGeometrySize(cgm::InterpolationStyle style)
{
    switch (style)
    {
    case cgm::InterpolationStyle::Parallel: return 2;
    case cgm::InterpolationStyle::Elliptical:
    case cgm::InterpolationStyle::Triangular: return 4;
    }
    return 0;
}

std::size_t interpolationColorCount(cgm::InterpolationStyle style, std::size_t stages)
{
    return style == cgm::InterpolationStyle::Triangular ? 3 : stages + 1;
}

double realValue(const cgm::RealOperand &value)
{
    if (const double *number = std::get_if<double>(&value))
        return *number;
    const cgm::FixedPointReal fixed = std::get<cgm::FixedPointReal>(value);
    return fixed.whole + std::ldexp(static_cast<double>(fixed.fraction), -32);
}

bool validInterpolationStages(cgm::InterpolationStyle style, const std::vector<cgm::RealOperand> &stages)
{
    if (style == cgm::InterpolationStyle::Triangular)
        return stages.empty();
    double previous = 0;
    for (const cgm::RealOperand &stage : stages)
    {
        const double value = realValue(stage);
        if (!std::isfinite(value) || value <= previous)
            return false;
        previous = value;
    }
    return !stages.empty();
}

bool positiveVdc(const cgm::NumericOperand &operand)
{
    return std::visit([](auto value) {
        if constexpr (std::is_same_v<decltype(value), cgm::FixedPointReal>)
            return value.whole > 0 || (value.whole == 0 && value.fraction != 0);
        else
            return std::isfinite(static_cast<double>(value)) && value > 0;
    }, operand);
}

cgm::VdcPoint vdcPair(const cgm::NumericOperand &first, const cgm::NumericOperand &second)
{
    const std::int64_t *x = std::get_if<std::int64_t>(&first);
    const std::int64_t *y = std::get_if<std::int64_t>(&second);
    if (x && y)
        return cgm::Point<std::int64_t>{*x, *y};
    if (x || y)
        throw std::invalid_argument("VDC coordinate types must match");
    const auto real = [](const cgm::NumericOperand &value) -> cgm::RealOperand {
        if (const double *number = std::get_if<double>(&value))
            return *number;
        return std::get<cgm::FixedPointReal>(value);
    };
    return cgm::RealVdcPoint{real(first), real(second)};
}

bool validSymbolOrientation(const cgm::VdcPoint &up, const cgm::VdcPoint &base)
{
    if (up.index() != base.index())
        return false;
    const auto vector = [](const cgm::VdcPoint &point) -> cgm::Point<double> {
        if (const cgm::Point<std::int64_t> *integer = std::get_if<cgm::Point<std::int64_t>>(&point))
            return {static_cast<double>(integer->x), static_cast<double>(integer->y)};
        const cgm::RealVdcPoint &real = std::get<cgm::RealVdcPoint>(point);
        return {realValue(real.x), realValue(real.y)};
    };
    const cgm::Point<double> u = vector(up);
    const cgm::Point<double> b = vector(base);
    const double us = std::max(std::abs(u.x), std::abs(u.y));
    const double bs = std::max(std::abs(b.x), std::abs(b.y));
    return std::isfinite(us) && std::isfinite(bs) && us > 0 && bs > 0
        && (u.x / us) * (b.y / bs) != (u.y / us) * (b.x / bs);
}

static bool validTileArrayAxis(const cgm::TileArrayAxis &axis)
{
    const double cellSize = realValue(axis.cellSize);
    return axis.tiles > 0 && axis.tiles <= INT32_MAX && axis.cellsPerTile > 0 && axis.cellsPerTile <= INT32_MAX
        && axis.imageOffset >= 0 && axis.imageOffset <= INT32_MAX && axis.imageCells > 0 && axis.imageCells <= INT32_MAX
        && axis.imageOffset + axis.imageCells <= axis.tiles * axis.cellsPerTile
        && std::isfinite(cellSize) && cellSize > 0;
}

int componentBitWidth(std::uint32_t limit)
{
    int width = 0;
    while (limit)
    {
        ++width;
        limit >>= 1;
    }
    return std::max(width, 1);
}

static bool tileBit(const cgm::TileBitstream &bits, std::size_t position)
{
    return ((bits.bytes[position / 8] >> (7 - position % 8)) & 1) != 0;
}

static bool zeroTileBits(const cgm::TileBitstream &bits, std::size_t start, std::size_t end)
{
    for (; start < end; ++start)
        if (tileBit(bits, start))
            return false;
    return true;
}

static std::uint64_t readTileBits(const cgm::TileBitstream &bits, std::size_t &position, unsigned width)
{
    std::uint64_t value = 0;
    for (unsigned bit = 0; bit < width; ++bit)
        value = (value << 1) | static_cast<std::uint64_t>(tileBit(bits, position++));
    return value;
}

static void validateTileColor(const cgm::TileBitstream &bits, std::size_t position, const TileColorFormat &format)
{
    for (unsigned component = 0; component < format.components; ++component)
        if (readTileBits(bits, position, format.componentWidth) > format.maximumValue)
            throw std::invalid_argument("Packed tile colour exceeds its component or index limit");
}

static int tileRunPrecision(const cgm::StructuredDataRecord &parameters)
{
    if (parameters.members.size() == 1)
    {
        const cgm::SdrMember &member = parameters.members.front();
        if (member.type == cgm::SdrType::Integer && member.values.size() == 1)
            if (const std::int64_t *width = std::get_if<std::int64_t>(&member.values.front()); width && *width > 0 && *width <= 64)
                return static_cast<int>(*width);
    }
    throw std::invalid_argument("Run length tile requires one integer run count precision");
}

std::size_t validateTilePayload(const cgm::TilePayload &payload, const cgm::TileArrayDefinition &array,
    const TileColorFormat &format, unsigned alignment)
{
    using cgm::TileCompression;
    const cgm::TileBitstream &bits = payload.cells;
    if (payload.rowPadding < 0 || payload.rowPadding > INT32_MAX || static_cast<int>(payload.compression) < 0
        || bits.bytes.size() != bits.bitCount / 8 + (bits.bitCount % 8 != 0)
        || (bits.bitCount % 8 && (bits.bytes.back() & ((1u << (8 - bits.bitCount % 8)) - 1))))
        throw std::invalid_argument("Invalid tile compression, row padding, or bitstream size");
    const int method = static_cast<int>(payload.compression);
    if (method <= 5 && !payload.parameters.members.empty())
        throw std::invalid_argument("This tile compression requires an empty parameter record");
    if (method <= 1)
    {
        if (bits.bitCount != 0)
            throw std::invalid_argument("Null-compressed tiles have no bitstream");
        return 0;
    }
    if (bits.bitCount == 0)
        throw std::invalid_argument("Expected a nonempty tile bitstream");
    if (payload.compression != TileCompression::Bitmap && payload.compression != TileCompression::RunLength)
        return bits.bitCount;

    const unsigned colorBits = format.componentWidth * format.components;
    const bool checkColor = format.maximumValue != UINT32_MAX
        && format.maximumValue < (std::uint64_t{1} << format.componentWidth) - 1;
    const std::uint64_t columns = static_cast<std::uint64_t>(array.path.cellsPerTile);
    const std::uint64_t rows = static_cast<std::uint64_t>(array.line.cellsPerTile);
    const std::uint64_t multiple = static_cast<std::uint64_t>(payload.rowPadding);
    const std::uint64_t rowWidth = multiple ? ((columns + multiple - 1) / multiple) * multiple : columns;
    const std::uint64_t cellCount = rowWidth * rows;
    std::size_t logical = 0;
    if (payload.compression == TileCompression::Bitmap)
    {
        if (cellCount > bits.bitCount / colorBits)
            throw std::invalid_argument("Truncated bitmap tile");
        logical = static_cast<std::size_t>(cellCount * colorBits);
        if (checkColor || rowWidth != columns)
            for (std::uint64_t row = 0; row < rows; ++row)
            {
                const std::size_t start = static_cast<std::size_t>(row * rowWidth * colorBits);
                const std::size_t end = static_cast<std::size_t>((row * rowWidth + columns) * colorBits);
                if (checkColor)
                    for (std::size_t position = start; position < end; position += colorBits)
                        validateTileColor(bits, position, format);
                if (!zeroTileBits(bits, end, static_cast<std::size_t>((row + 1) * rowWidth * colorBits)))
                    throw std::invalid_argument("Tile row padding must be zero");
            }
    }
    else
    {
        const unsigned precision = static_cast<unsigned>(tileRunPrecision(payload.parameters));
        std::uint64_t cells = 0;
        while (cells < cellCount)
        {
            if (bits.bitCount - logical < precision + colorBits)
                throw std::invalid_argument("Truncated tile run");
            const std::uint64_t length = readTileBits(bits, logical, precision);
            if (length == 0 || length > cellCount - cells)
                throw std::invalid_argument("Tile run exceeds the array dimensions");
            if (checkColor)
                validateTileColor(bits, logical, format);
            if (rowWidth != columns && length > columns - std::min(columns, cells % rowWidth)
                && !zeroTileBits(bits, logical, logical + colorBits))
                throw std::invalid_argument("Tile run contains nonzero row padding");
            logical += colorBits;
            cells += length;
        }
    }
    const std::size_t padding = (alignment - logical % alignment) % alignment;
    if (bits.bitCount - logical != padding || !zeroTileBits(bits, logical, bits.bitCount))
        throw std::invalid_argument("Invalid trailing tile padding");
    return logical;
}

void validateIso2022FinalByte(std::uint8_t finalByte)
{
    if (finalByte < 0x40 || finalByte > 0x7e || finalByte == iso2022Return)
        throw std::invalid_argument("Invalid ISO 2022 clear-text designation final byte");
}

bool isApplicationElement(int elementClass, int id)
{
    return (elementClass == 0 && id >= B_Application && id <= E_Application)
        || (elementClass == 9 && id == ApplicationAttributeId);
}

bool ApplicationScopes::canBegin(std::string_view identifier, std::string_view type,
    cgm::ApplicationInheritance inheritance) const
{
    if (inheritance != cgm::ApplicationInheritance::StateList
        && inheritance != cgm::ApplicationInheritance::ApplicationStructure)
        return false;
    const auto previous = m_definitions.find(identifier);
    if (previous != m_definitions.end() && (previous->second.type != type
        || previous->second.inheritance != inheritance || previous->second.picture != m_picture))
        return false;
    return std::none_of(m_frames.begin(), m_frames.end(), [identifier](const ApplicationFrame &frame) {
        return frame.identifier == identifier;
    });
}

bool ApplicationScopes::allows(int elementClass, int id, bool pictureBody, bool segment,
    bool primitiveOpen, bool textOpen) const
{
    if (!m_frames.empty() && !current().inBody)
        return (elementClass == 9 && id == ApplicationAttributeId)
            || (elementClass == 0 && id == B_ApplicationBody);
    if (elementClass == 9)
        return false;
    if (elementClass != 0)
        return true;
    if (id == B_Application)
        return pictureBody && !segment && !primitiveOpen && (m_frames.empty() || !current().spansText);
    if (id == B_ApplicationBody)
        return false;
    if (id == E_Application)
        return !m_frames.empty() && !segment && !primitiveOpen
            && (current().spansText ? textOpen && current().hasSubstring : !textOpen);
    return m_frames.empty() || (id != E_Pic && id != E_Mf);
}

void ApplicationScopes::begin(std::string_view identifier, std::string_view type,
    cgm::ApplicationInheritance inheritance, bool spansText)
{
    m_definitions.try_emplace(std::string(identifier), Definition{std::string(type), inheritance, m_picture});
    m_frames.push_back({std::string(identifier), inheritance, false, spansText, false});
}

void ApplicationScopes::nextPicture()
{
    ++m_picture;
}

void ApplicationScopes::advance(int elementClass, int id)
{
    if (m_frames.empty())
        return;
    if (elementClass == 0 && id == B_ApplicationBody)
        m_frames.back().inBody = true;
    if (elementClass == 4 && id == App_Text)
        m_frames.back().hasSubstring = true;
}

bool ApplicationScopes::finalAppendAllowed() const
{
    return m_frames.empty() || !current().spansText;
}

bool ApplicationScopes::hasContextIndependentFrame() const
{
    return std::any_of(m_frames.begin(), m_frames.end(), [](const ApplicationFrame &frame) {
        return frame.inheritance == cgm::ApplicationInheritance::ApplicationStructure;
    });
}

const ApplicationFrame &ApplicationScopes::current() const
{
    return m_frames.back();
}

void ApplicationScopes::end()
{
    m_frames.pop_back();
}

bool validTileArray(const cgm::TileArrayDefinition &definition)
{
    const int path = static_cast<int>(definition.pathDirection);
    const int line = static_cast<int>(definition.lineDirection);
    return path >= 0 && path <= 3 && line >= 0 && line <= 1
        && validTileArrayAxis(definition.path) && validTileArrayAxis(definition.line);
}

std::uint64_t tileArrayCount(const cgm::TileArrayDefinition &definition)
{
    return static_cast<std::uint64_t>(definition.path.tiles) * static_cast<std::uint64_t>(definition.line.tiles);
}

bool isTileElement(int elementClass, int id)
{
    return elementClass == 4 && (id == BitonalTileId || id == TileId);
}

bool validSpline(const cgm::SplineCurve &curve, bool rational, const std::vector<cgm::RealOperand> &weights)
{
    const std::size_t count = curve.controlPoints.size();
    if (curve.order <= 0 || static_cast<std::size_t>(curve.order) > count
        || curve.knots.size() < count || curve.knots.size() - count != static_cast<std::size_t>(curve.order)
        || (rational ? weights.size() != count : !weights.empty()))
        return false;
    double previous = -std::numeric_limits<double>::infinity();
    for (const cgm::RealOperand &knot : curve.knots)
    {
        const double value = realValue(knot);
        if (!std::isfinite(value) || value < previous)
            return false;
        previous = value;
    }
    const double start = realValue(curve.start);
    const double end = realValue(curve.end);
    // Corrigendum 1 changes the non-rational upper bound to the (n+1)st knot.
    return std::isfinite(start) && std::isfinite(end) && start <= end
        && start >= realValue(curve.knots[static_cast<std::size_t>(curve.order - 1)])
        && end <= realValue(curve.knots[rational ? count - 1 : count])
        && std::all_of(weights.begin(), weights.end(), [](const cgm::RealOperand &weight) {
            return std::isfinite(realValue(weight));
        });
}

bool validBezier(cgm::BezierContinuity continuity, std::size_t points)
{
    return points >= 4 && ((continuity == cgm::BezierContinuity::Discontinuous && points % 4 == 0)
        || (continuity == cgm::BezierContinuity::Continuous && (points - 1) % 3 == 0));
}

bool validConicPoints(std::initializer_list<cgm::VdcPoint> points)
{
    const cgm::VdcPoint *center = points.begin();
    if (!distinctVdcPoints(center[0], center[1]) || !distinctVdcPoints(center[0], center[2])
        || !distinctVdcPoints(center[1], center[2]))
        return false;
    if (points.size() == 3)
        return true;
    const cgm::VdcPoint zero = center[0].index() == 0
        ? cgm::VdcPoint{cgm::Point<std::int64_t>{}} : cgm::VdcPoint{cgm::RealVdcPoint{}};
    return distinctVdcPoints(zero, center[3]) && distinctVdcPoints(zero, center[4]);
}

bool distinctVdcPoints(const cgm::VdcPoint &first, const cgm::VdcPoint &second)
{
    if (first.index() != second.index())
        return false;
    if (const cgm::Point<std::int64_t> *point = std::get_if<cgm::Point<std::int64_t>>(&first))
    {
        const cgm::Point<std::int64_t> &other = std::get<cgm::Point<std::int64_t>>(second);
        return point->x != other.x || point->y != other.y;
    }
    const cgm::RealVdcPoint &a = std::get<cgm::RealVdcPoint>(first);
    const cgm::RealVdcPoint &b = std::get<cgm::RealVdcPoint>(second);
    return realValue(a.x) != realValue(b.x) || realValue(a.y) != realValue(b.y);
}

void validateHatchDefinition(int index, cgm::HatchStyle style, const std::vector<int> &gaps,
    const std::vector<int> &lineTypes)
{
    if (index >= 0 || (style != cgm::HatchStyle::Parallel && style != cgm::HatchStyle::Crosshatch)
        || gaps.empty() || gaps.size() != lineTypes.size()
        || std::any_of(gaps.begin(), gaps.end(), [](int gap) { return gap <= 0; })
        || std::any_of(lineTypes.begin(), lineTypes.end(), [](int type) { return type == 0; }))
        throw std::invalid_argument("Invalid hatch style definition");
}

std::string quotedSdrString(std::string_view value, char quote)
{
    std::string token(1, quote);
    for (char c : value)
    {
        if (c == quote)
            token += c;
        token += c;
    }
    token += quote;
    return token;
}

bool validFontProperty(const cgm::FontProperty &property, std::size_t fontCount)
{
    using cgm::SdrType;
    if (property.indicator <= 0 || property.priority < 0 || property.value.members.size() != 1)
        return false;
    const cgm::SdrMember &member = property.value.members.front();
    constexpr SdrType types[]{SdrType::Index, SdrType::Integer, SdrType::FixedString,
        SdrType::FixedString, SdrType::Index, SdrType::Index, SdrType::Index, SdrType::Index,
        SdrType::Unsigned32, SdrType::Real, SdrType::Real, SdrType::Real, SdrType::Unsigned8, SdrType::Index};
    if (property.indicator > static_cast<std::int64_t>(std::size(types)))
        return true;
    if (member.type != types[property.indicator - 1] || member.values.empty())
        return false;
    if (property.indicator == 13)
        return member.values.size() == 3;
    if (property.indicator != 8 && property.indicator != 9 && member.values.size() != 1)
        return false;
    if (property.indicator == 1)
    {
        const std::int64_t *index = std::get_if<std::int64_t>(&member.values.front());
        return index && *index > 0 && static_cast<std::uint64_t>(*index) <= fontCount;
    }
    if (property.indicator >= 10 && property.indicator <= 12)
    {
        const cgm::RealOperand *value = std::get_if<cgm::RealOperand>(&member.values.front());
        return value && std::isfinite(realValue(*value)) && realValue(*value) > 0;
    }
    if (property.indicator == 2 || property.indicator == 8)
        return std::all_of(member.values.begin(), member.values.end(), [](const cgm::SdrValue &value) {
            const std::int64_t *number = std::get_if<std::int64_t>(&value);
            return number && *number > 0;
        });
    return true;
}

bool validGlyphMapping(const cgm::GlyphMapping &mapping, std::size_t characterSetCount)
{
    const int type = static_cast<int>(mapping.basisSet.type);
    if (mapping.characterSetIndex <= 0 || static_cast<std::uint64_t>(mapping.characterSetIndex) <= characterSetCount
        || type < 0 || type > 4 || mapping.basisSet.designation.empty() || mapping.octetsPerCode <= 0
        || static_cast<std::uint64_t>(mapping.octetsPerCode) > maxSdrBytes)
        return false;
    for (const cgm::GlyphRun &run : mapping.runs)
    {
        if (run.count == 0 || run.firstCode.size() != static_cast<std::uint64_t>(mapping.octetsPerCode)
            || run.firstGlyph > UINT32_MAX - static_cast<unsigned>(run.count - 1))
            return false;
        unsigned carry = run.count - 1;
        for (auto byte = run.firstCode.rbegin(); byte != run.firstCode.rend() && carry; ++byte)
            carry = (*byte + carry) >> 8;
        if (carry)
            return false;
    }
    return true;
}

std::string decimalGlyphCode(const std::vector<std::uint8_t> &bytes)
{
    std::string reversed(1, '0');
    for (std::uint8_t byte : bytes)
    {
        unsigned carry = byte;
        for (char &digit : reversed)
        {
            carry += static_cast<unsigned>(digit - '0') * 256;
            digit = static_cast<char>('0' + carry % 10);
            carry /= 10;
        }
        while (carry)
        {
            reversed.push_back(static_cast<char>('0' + carry % 10));
            carry /= 10;
        }
    }
    return std::string(reversed.rbegin(), reversed.rend());
}

std::vector<std::uint8_t> glyphCodeBytes(std::string_view number, std::size_t width)
{
    std::vector<std::uint8_t> reversed;
    if (!number.empty() && number.front() == '+')
        number.remove_prefix(1);
    if (number.empty())
        throw std::invalid_argument("Empty glyph code");
    for (char digit : number)
    {
        if (digit < '0' || digit > '9')
            throw std::invalid_argument("Invalid glyph code");
        unsigned carry = static_cast<unsigned>(digit - '0');
        for (std::uint8_t &byte : reversed)
        {
            carry += static_cast<unsigned>(byte) * 10;
            byte = static_cast<std::uint8_t>(carry);
            carry >>= 8;
        }
        if (carry)
        {
            if (reversed.size() == width)
                throw std::out_of_range("Glyph code exceeds its octet width");
            reversed.push_back(static_cast<std::uint8_t>(carry));
        }
    }
    reversed.resize(width);
    return std::vector<std::uint8_t>(reversed.rbegin(), reversed.rend());
}

int directoryLocationWidth(cgm::DirectoryLocationType type)
{
    switch (type)
    {
    case cgm::DirectoryLocationType::Unsigned8: return 8;
    case cgm::DirectoryLocationType::Unsigned16: return 16;
    case cgm::DirectoryLocationType::Unsigned32: return 32;
    }
    throw std::invalid_argument("Invalid directory location data type");
}

std::uint32_t directoryLocationLimit(cgm::DirectoryLocationType type)
{
    return static_cast<std::uint32_t>((std::uint64_t{1} << directoryLocationWidth(type)) - 1);
}

void validatePictureDirectory(cgm::DirectoryLocationType type, const std::vector<cgm::PictureDirectoryEntry> &entries)
{
    const std::uint32_t limit = directoryLocationLimit(type);
    if (entries.empty())
        throw std::invalid_argument("Picture directory requires at least one entry");
    for (const cgm::PictureDirectoryEntry &entry : entries)
        if (entry.pictureLocation > limit || entry.applicationStructureDirectoryLocation > limit)
            throw std::out_of_range("Picture directory location exceeds the selected width");
}

bool validColorCalibration(const cgm::ColorCalibration &calibration, cgm::ColorModel model)
{
    const int selection = static_cast<int>(calibration.selection);
    const bool permitted = (selection >= 1 && selection <= 2)
        || (model == cgm::ColorModel::RGB && (selection == 3 || selection == 4))
        || (model == cgm::ColorModel::CMYK && selection == 9)
        || (model == cgm::ColorModel::RGBRelated && selection >= 5 && selection <= 8);
    const auto &tables = calibration.lookupTables;
    const std::size_t count = tables[0].size();
    if (!permitted || tables[1].size() != count || tables[2].size() != count
        || (!tables[0].empty() && model != cgm::ColorModel::RGB && model != cgm::ColorModel::RGBRelated)
        || (!calibration.gridLocations.empty() && model != cgm::ColorModel::CMYK)
        || calibration.gridLocations.size() != calibration.gridValues.size())
        return false;
    for (std::size_t i = 0; i < count; ++i)
        if (tables[0][i][0] != tables[1][i][0] || tables[0][i][0] != tables[2][i][0])
            return false;
    return true;
}

bool colorExtentUsesComponents(cgm::ColorModel model)
{
    return model == cgm::ColorModel::RGB || model == cgm::ColorModel::CMYK;
}

std::size_t directColorComponentCount(cgm::ColorModel model)
{
    return model == cgm::ColorModel::CMYK ? 4 : 3;
}

bool isAdvancedStrokeAttribute(int id)
{
    return (id >= LCap && id <= LTypeOffset) || (id >= ECap && id <= ETypeOffset);
}

bool validStrokeReal(int id, const cgm::RealOperand &value)
{
    if (const double *number = std::get_if<double>(&value))
        return std::isfinite(*number) && *number >= 0 && (id == MitreLimitId || *number <= 1);
    const cgm::FixedPointReal fixed = std::get<cgm::FixedPointReal>(value);
    return fixed.whole >= 0 && (id == MitreLimitId || fixed.whole == 0
        || (fixed.whole == 1 && fixed.fraction == 0));
}

int scopeElementVersion(int elementClass, int id)
{
    if ((elementClass == 1 && id == PictureDirectoryId) || (elementClass == 2 && id == ApplicationDirectoryId)
        || isApplicationElement(elementClass, id))
        return 4;
    if ((elementClass == 3 && (id == TranspCellColor || id == ProtRegion || id == GenTextMode || id == MitreLimitId))
        || (elementClass == 5 && isAdvancedStrokeAttribute(id))
        || (elementClass == 1 && id >= ColorModelId && id <= SymbolLibraryListId)
        || (elementClass == 2 && id >= InteriorModeId && id <= GeoPatternDef)
        || (elementClass == 5 && id >= TextScore && id <= SymbolOrientationId)
        || (elementClass == 4 && id >= HyperbolicArcId && id <= TileId)
        || (elementClass == 0 && id >= B_ProtRegion && id <= E_TileArray))
        return 3;
    if (elementClass == 8 || (elementClass == 1 && (id == NamePrec || id == MaxVdcExt || id == SegPriExt))
        || (elementClass == 0 && (id == B_Seg || id == E_Seg || id == B_Figure || id == E_Figure))
        || (elementClass == 3 && id >= LineClipMode && id <= NewRegion)
        || (elementClass == 4 && id == ConnectingEdge) || (elementClass == 5 && id == PickId)
        || (elementClass == 3 && (id == SavePrimCtx || id == RestorePrimCtx)))
        return 2;
    return 1;
}

static bool figurePrimitive(int id)
{
    return id == PolyLine || id == Dis_Poly || (id >= C_Polygon && id <= Poly_Set)
        || (id >= Gen_D_Prim && id <= PolyBezierId);
}

bool isPrimitiveScopeDelimiter(int id)
{
    return id == B_Figure || id == E_Figure || (id >= B_ProtRegion && id <= E_TileArray);
}

static bool compoundPrimitive(int id)
{
    return id == PolyLine || id == Dis_Poly || id == Gen_D_Prim || id == Circ_3
        || id == Circ_Centre || id == Ellip_Arc || id == Circ_C_Reversed || (id >= HyperbolicArcId && id <= PolyBezierId);
}

bool allowsPrimitiveScope(PrimitiveScope scope, int elementClass, int id)
{
    if (scope == PrimitiveScope::None)
        return !(elementClass == 0 && (id == E_Figure || id == E_ProtRegion || id == E_CompoundLine || id == E_CompoundTextPath || id == E_TileArray))
            && !isTileElement(elementClass, id)
            && !(elementClass == 3 && id == NewRegion)
            && !(elementClass == 4 && id == ConnectingEdge);
    if (scope == PrimitiveScope::TileArray)
        return (elementClass == 0 && (id == No_Op || id == E_TileArray))
            || isTileElement(elementClass, id) || elementClass == 6 || elementClass == 7;
    if (scope == PrimitiveScope::CompoundLine || scope == PrimitiveScope::CompoundTextPath)
    {
        if (elementClass == 0)
            return id == No_Op || id == (scope == PrimitiveScope::CompoundLine ? E_CompoundLine : E_CompoundTextPath);
        if (elementClass == 3)
            return id == vdcIntPrec || id == vdcRPrec;
        if (elementClass == 4)
            return compoundPrimitive(id);
        return elementClass == 6 || elementClass == 7;
    }
    if (scope == PrimitiveScope::ProtectionRegion)
    {
        if (elementClass == 0)
            return id == E_ProtRegion || id == No_Op;
        if (elementClass == 3)
            return id == vdcIntPrec || id == vdcRPrec || id == NewRegion;
        if (elementClass == 4)
            return figurePrimitive(id) && id != ConnectingEdge;
        return elementClass == 6 || elementClass == 7;
    }
    if (elementClass == 0)
        return id == E_Figure || id == No_Op;
    if (elementClass == 3)
        return id == vdcIntPrec || id == vdcRPrec || id == AuxCol || id == Transp || id == NewRegion;
    if (elementClass == 4)
        return figurePrimitive(id);
    if (elementClass == 5)
        return (id >= EdBIndex && id <= EdVis) || id == AspsFlags;
    return elementClass == 6 || elementClass == 7;
}

PrimitiveScope nextPrimitiveScope(PrimitiveScope scope, int elementClass, int id)
{
    if (elementClass == 0 && id == B_Figure)
        return PrimitiveScope::Figure;
    if (elementClass == 0 && id == B_ProtRegion)
        return PrimitiveScope::ProtectionRegion;
    if (elementClass == 0 && id == B_CompoundLine)
        return PrimitiveScope::CompoundLine;
    if (elementClass == 0 && id == B_CompoundTextPath)
        return PrimitiveScope::CompoundTextPath;
    if (elementClass == 0 && id == B_TileArray)
        return PrimitiveScope::TileArray;
    if (elementClass == 0 && isPrimitiveScopeDelimiter(id))
        return PrimitiveScope::None;
    return scope;
}

bool allowsTextContinuation(int elementClass, int elementId)
{
    if (elementClass == 0)
        return elementId == No_Op;
    if (elementClass == 3)
        return elementId == AuxCol || elementId == Transp;
    if (elementClass == 4)
        return elementId == App_Text;
    if (elementClass == 6)
        return elementId == C_Escape;
    if (elementClass != 5)
        return false;
    switch (elementId)
    {
    case TFIndex: case TPrec: case CExpFac: case CSpace: case TColour: case CHeight:
    case CSetIndex: case AltCSetIndex: case TBIndex: case TextScore:
        return true;
    default:
        return false;
    }
}

void validateTextFlag(cgm::TextFlag flag)
{
    if (flag != cgm::TextFlag::Final && flag != cgm::TextFlag::NotFinal)
        throw std::invalid_argument("Invalid text finality");
}

static bool equalFixedToDouble(cgm::FixedPointReal fixed, double value)
{
    const double whole = std::floor(value);
    return whole == fixed.whole && std::ldexp(value - whole, 32) == fixed.fraction;
}

bool equalVdc(const cgm::RealVdcCoordinate &a, const cgm::RealVdcCoordinate &b)
{
    if (const double *first = std::get_if<double>(&a))
    {
        if (const double *second = std::get_if<double>(&b))
            return *first == *second;
        return equalFixedToDouble(std::get<cgm::FixedPointReal>(b), *first);
    }
    const cgm::FixedPointReal first = std::get<cgm::FixedPointReal>(a);
    if (const double *second = std::get_if<double>(&b))
        return equalFixedToDouble(first, *second);
    const cgm::FixedPointReal second = std::get<cgm::FixedPointReal>(b);
    return first.whole == second.whole && first.fraction == second.fraction;
}

const char *arcClosureName(cgm::ArcClosure closure)
{
    switch (closure)
    {
    case cgm::ArcClosure::Pie:
        return " Pie";
    case cgm::ArcClosure::Chord:
        return " Chord";
    }
    throw std::invalid_argument("Invalid arc closure");
}

bool isNegativeVdc(const cgm::RealVdcCoordinate &coordinate)
{
    if (const double *value = std::get_if<double>(&coordinate))
        return *value < 0;
    return std::get<cgm::FixedPointReal>(coordinate).whole < 0;
}

bool isSizeSpecificationModeElement(int elementId)
{
    return elementId == LWidSpecMode || elementId == MarkSizSpecMode || elementId == EdWidSpecMode || elementId == InteriorModeId;
}

bool supportsSizeSpecificationMode(cgm::SpecificationMode mode, int version)
{
    switch (mode)
    {
    case cgm::SpecificationMode::Absolute:
    case cgm::SpecificationMode::Scaled:
        return true;
    case cgm::SpecificationMode::Fractional:
    case cgm::SpecificationMode::Millimetres:
        return version >= 3;
    }
    return false;
}

bool isSupportedBinaryVdcIntegerWidth(std::int64_t width)
{
    return width == 16 || width == 24 || width == 32;
}

bool isSupportedBinaryIntegerWidth(std::int64_t width)
{
    return width == 8 || isSupportedBinaryVdcIntegerWidth(width);
}

bool isSupportedBinaryRealPrecision(cgm::RealPrecision representation,
    std::int64_t exponentOrWholeWidth, std::int64_t fractionWidth)
{
    if (representation == cgm::RealPrecision::Floating)
    {
        return (exponentOrWholeWidth == 9 && fractionWidth == 23)
            || (exponentOrWholeWidth == 12 && fractionWidth == 52);
    }
    return representation == cgm::RealPrecision::Fixed
        && ((exponentOrWholeWidth == 16 && fractionWidth == 16)
            || (exponentOrWholeWidth == 32 && fractionWidth == 32));
}

const char *clearTextElementName(cgm::ElementId element)
{
    const char *name = elementName(element);
    if (!name)
        throw std::invalid_argument("Element has no clear-text CGM name");
    return name;
}
