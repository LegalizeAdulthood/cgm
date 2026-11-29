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
