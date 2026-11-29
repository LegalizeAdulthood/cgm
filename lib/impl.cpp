#include "impl.h"

#include <iterator>
#include <stdexcept>

/* metafile elements */
const char *const cgmt_delim[] = {
    "", "BegMF", "EndMF", "BegPic", "BegPicBody", "EndPic"
};

/* metafile descriptors */
const char *const cgmt_mfdesc[] = {
    "", "MFVersion", "MFDesc", "VDCType", "IntegerPrec", "RealPrec",
    "IndexPrec", "ColrPrec", "ColrIndexPrec", "MaxColrIndex", "ColrValueExt",
    "MFElemList", "MFDefaults", "FontList", "CharSetList", "CharCoding"
};

/* page descriptors */
const char *const cgmt_pdesc[] = {
    "", "ScaleMode", "ColrMode", "LineWidthMode", "MarkerSizeMode",
    "EdgeWidthMode", "VDCExt", "BackColr"
};

/* control elements */
const char *const cgmt_control[] = {
    "", "VDCIntegerPrec", "VDCRealPrec", "AuxColr",
    "Transparency", "ClipRect", "Clip"
};

/* graphical primitives */
const char *const cgmt_gprim[] = {
    "", "Line", "DisjtLine", "Marker", "Text", "RestrText", "ApndText",
    "Polygon", "PolygonSet", "CellArray", "GDP", "Rect", "Circle", "Arc3Pt",
    "Arc3PtClose", "ArcCtr", "ArcCtrClose", "Ellipse", "EllipArc",
    "EllipArcClose"
};

/* attribute elements */
const char *const cgmt_attr[] = {
    "", "LineIndex", "LineType", "LineWidth", "LineColr", "MarkerIndex",
    "MarkerType", "MarkerSize", "MarkerColr", "TextIndex", "TextFontIndex",
    "TextPrec", "CharExpan", "CharSpace", "TextColr", "CharHeight", "CharOri",
    "TextPath", "TextAlign", "CharSetIndex", "AltCharSetIndex", "FillIndex",
    "IntStyle", "FillColr", "HatchIndex", "PatIndex", "EdgeIndex", "EdgeType",
    "EdgeWidth", "EdgeColr", "EdgeVis", "FillRefPt", "PatTable", "PatSize",
    "ColrTable", "ASF"
};

/* escape element */
const char *const cgmt_escape[] = {
    "", "Escape"
};

/* external elements */
const char *const cgmt_external[] = {
    "", "Message", "ApplData"
};

const char *const *const cgmt_cptr[8] = {
    cgmt_delim, cgmt_mfdesc, cgmt_pdesc, cgmt_control, cgmt_gprim, cgmt_attr,
    cgmt_escape, cgmt_external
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
    std::size(cgmt_escape), std::size(cgmt_external)
};

}

std::optional<cgm::ElementId> clearTextElementId(std::string_view uppercaseName)
{
    for (int elementClass = 0; elementClass < static_cast<int>(std::size(classSizes)); ++elementClass)
    {
        for (int id = 1; id < static_cast<int>(classSizes[elementClass]); ++id)
        {
            const std::string_view candidate(cgmt_cptr[elementClass][id]);
            if (candidate.size() != uppercaseName.size())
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
    if (element.elementClass < 0 || element.elementClass >= 8 || element.elementId <= 0
        || static_cast<std::size_t>(element.elementId) >= classSizes[element.elementClass])
    {
        throw std::invalid_argument("Element has no clear-text CGM name");
    }
    return cgmt_cptr[element.elementClass][element.elementId];
}
