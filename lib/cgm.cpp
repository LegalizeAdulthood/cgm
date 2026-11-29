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

static std::string asCString(std::string_view value)
{
    if (value.find('\0') != std::string_view::npos)
        throw std::logic_error("Embedded null bytes require a length-aware writer");
    return std::string(value);
}

void MetafileWriter::beginMetafile(std::string_view identifier)
{
    beginMetafile(asCString(identifier).c_str());
}

void MetafileWriter::beginPicture(std::string_view identifier)
{
    beginPicture(asCString(identifier).c_str());
}

void MetafileWriter::metafileDescription(std::string_view value)
{
    metafileDescription(asCString(value).c_str());
}

void MetafileWriter::text(Point<int> point, TextFlag flag, std::string_view value)
{
    text(point, flag, asCString(value).c_str());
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
