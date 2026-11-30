#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <iostream>
#include <memory>
#include <stdexcept>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>

#if !defined(VMS) && !defined(_WIN32)
#include <unistd.h>
#endif

#include <cgm/cgm.h>

#include "binary.h"
#include "gkscore.h"
#include "impl.h"
#include "raster.h"

namespace cgm
{

static std::int64_t signedIntegerLimit(int width)
{
    return std::int64_t{1} << (width - 1);
}

BinaryMetafileWriter::BinaryMetafileWriter(std::ostream &stream)
    : MetafileStreamWriter(stream)
{
}

BinaryMetafileWriter::BinaryMetafileWriter(int fd)
    : MetafileStreamWriter(fd)
{
}

void BinaryMetafileWriter::appendBufferByte(char chr)
{
    if (m_outputIndex >= max_buffer)
        flushBuffer();

    m_output[m_outputIndex++] = chr;
}

void BinaryMetafileWriter::startElement(int elemClass, int elemCode)
{
    prepareElement(elemClass, elemCode);
    m_cmdHdr = m_cmdBuffer;
    m_cmdData = m_cmdHdr + hdr_long;

    m_cmdHdr[0] = static_cast<char>(elemClass << 4 | elemCode >> 3);
    m_cmdHdr[1] = static_cast<char>(elemCode << 5);
    m_cmdIndex = 0;
    m_partition = 1;
}

void BinaryMetafileWriter::flushElement(Flush flag)
{
    if ((flag == Flush::Final) && (m_partition == 1) && (m_cmdIndex <= max_short))
    {
        m_cmdHdr[1] |= m_cmdIndex;

        /* flush out the header */
        for (int i = 0; i < hdr_short; ++i)
        {
            appendBufferByte(m_cmdHdr[i]);
        }
    }
    else
    {
        /* need a long form */
        if (m_partition == 1)
        {
            /* first one */
            m_cmdHdr[1] |= 31;

            for (int i = 0; i < hdr_short; ++i)
            {
                appendBufferByte(m_cmdHdr[i]);
            }
        }

        m_cmdHdr[2] = m_cmdIndex >> 8;
        m_cmdHdr[3] = m_cmdIndex & 255;

        if (flag == Flush::Intermediate)
        {
            m_cmdHdr[2] |= 1 << 7; /* more come */
        }

        /* flush out the header */
        for (int i = hdr_short; i < hdr_long; ++i)
        {
            appendBufferByte(m_cmdHdr[i]);
        }
    }

    /* now flush out the data */
    for (int i = 0; i < m_cmdIndex; ++i)
    {
        appendBufferByte(m_cmdData[i]);
    }

    if (m_cmdIndex % 2)
    {
        appendBufferByte('\0');
    }

    m_cmdIndex = 0;
    ++m_partition;
    if (flag == Flush::Final)
        recordElement();
}

void BinaryMetafileWriter::writeByte(int value)
{
    const char byte = static_cast<char>(value);
    writeByteRange(&byte, 1);
}

void BinaryMetafileWriter::writeByteRange(const char *bytes, std::size_t count)
{
    while (count > 0)
    {
        if (m_cmdIndex == max_long)
        {
            flushElement(Flush::Intermediate);
        }

        const int chunkLength = static_cast<int>(std::min(count, static_cast<std::size_t>(max_long - m_cmdIndex)));
        std::copy_n(bytes, chunkLength, m_cmdData + m_cmdIndex);
        m_cmdIndex += chunkLength;
        bytes += chunkLength;
        count -= chunkLength;
    }
}

void BinaryMetafileWriter::writeString(std::string_view value)
{
    writeBinaryStringPayload(value, [this](std::string_view bytes) {
        if (!bytes.empty())
            writeByteRange(bytes.data(), bytes.size());
    });
}

void BinaryMetafileWriter::writeSignedIntPrecision(int value, int precision)
{
    const std::int64_t limit = signedIntegerLimit(precision);
    if (value < -limit || value >= limit)
    {
        throw std::out_of_range("Signed operand exceeds its binary precision");
    }


    writeUnsignedInt(static_cast<unsigned int>(value), precision);
}

void BinaryMetafileWriter::writeUnsignedInt(std::uint64_t value, int precision)
{
    unsigned char buffer[sizeof(value)];
    const int length = precision / byte_size;
    for (int i = length - 1; i >= 0; --i)
    {
        buffer[i] = static_cast<unsigned char>(value & byte_mask);
        value >>= byte_size;
    }

    writeByteRange(reinterpret_cast<const char *>(buffer), length);
}

std::uint64_t BinaryMetafileWriter::encodeFloatingPoint(double value, int width)
{
    static_assert(sizeof(float) == sizeof(std::uint32_t) && std::numeric_limits<float>::is_iec559);
    static_assert(sizeof(double) == sizeof(std::uint64_t) && std::numeric_limits<double>::is_iec559);
    if (!std::isfinite(value) || (width == 32 && std::abs(value) > std::numeric_limits<float>::max()))
    {
        throw std::out_of_range("Real operand exceeds its binary floating-point precision");
    }

    if (width == 32)
    {
        const float narrowed = static_cast<float>(value);
        std::uint32_t bits;
        std::memcpy(&bits, &narrowed, sizeof(bits));
        return bits;
    }

    std::uint64_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

std::uint64_t BinaryMetafileWriter::encodeReal(double value) const
{
    return m_realRepresentation == RealPrecision::Fixed
        ? encodeFixedPoint(value, m_realWidth / 2)
        : encodeFloatingPoint(value, m_realWidth);
}

int BinaryMetafileWriter::fixedPointWidth() const
{
    if (m_realRepresentation != RealPrecision::Fixed)
    {
        throw std::logic_error("The selected real representation is not fixed point");
    }
    return m_realWidth / 2;
}

std::uint64_t BinaryMetafileWriter::encodeFixedPoint(double value, int width)
{
    const double limit = static_cast<double>(signedIntegerLimit(width));
    if (!(value >= -limit && value < limit))
    {
        throw std::out_of_range("Real operand exceeds its binary fixed-point precision");
    }

    // The low bits of the scaled integer hold the unsigned fraction.
    const double scaled = std::floor(std::ldexp(value, width));
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(scaled));
}

std::uint64_t BinaryMetafileWriter::encodeFixedPoint(FixedPointReal value) const
{
    return encodeFixedPoint(value, fixedPointWidth());
}

std::uint64_t BinaryMetafileWriter::encodeFixedPoint(FixedPointReal value, int width)
{
    const std::int64_t limit = signedIntegerLimit(width);
    const int shift = 32 - width;
    const std::uint32_t fraction = value.fraction >> shift;
    if (value.whole < -limit || value.whole >= limit || (fraction << shift) != value.fraction)
    {
        throw std::out_of_range("Exact operand exceeds its binary fixed-point precision");
    }

    return (static_cast<std::uint64_t>(value.whole) << width) | fraction;
}

std::uint64_t BinaryMetafileWriter::encodeVdcReal(const RealVdcCoordinate &value) const
{
    const double *real = std::get_if<double>(&value);
    if (m_vdcPrecision.realRepresentation == RealPrecision::Fixed)
    {
        return real ? encodeFixedPoint(*real, m_vdcPrecision.realWidth / 2)
                    : encodeFixedPoint(std::get<FixedPointReal>(value), m_vdcPrecision.realWidth / 2);
    }
    if (!real)
        throw std::logic_error("Exact fixed-point coordinates require fixed-point VDC precision");
    return encodeFloatingPoint(*real, m_vdcPrecision.realWidth);
}

void BinaryMetafileWriter::writeRealAttribute(int elementCode, std::uint64_t bits)
{
    writeAttribute(elementCode, bits, m_realWidth);
}

BinaryMetafileWriter::EncodedSize BinaryMetafileWriter::encodeSize(SpecificationMode mode, double value, bool allowNegative) const
{
    if (!allowNegative && value < 0)
        throw std::out_of_range("Size must be nonnegative");
    if (mode != SpecificationMode::Absolute)
        return {encodeReal(value), m_realWidth};
    if (m_vdcType == VdcType::Real)
        return {encodeVdcReal(value), m_vdcPrecision.realWidth};

    const int coordinate = integerVdcSize(value);
    validateIntegerVdc(coordinate);
    return {static_cast<std::uint64_t>(coordinate), m_vdcPrecision.integerWidth};
}

BinaryMetafileWriter::EncodedSize BinaryMetafileWriter::encodeSize(SpecificationMode mode, FixedPointReal value, bool allowNegative) const
{
    if (!allowNegative && value.whole < 0)
        throw std::out_of_range("Size must be nonnegative");
    if (mode != SpecificationMode::Absolute)
        return {encodeFixedPoint(value), m_realWidth};
    if (m_vdcType == VdcType::Real)
        return {encodeVdcReal(value), m_vdcPrecision.realWidth};
    if (value.fraction != 0)
        throw std::out_of_range("Absolute size requires an integer VDC operand");
    return encodeSize(mode, static_cast<double>(value.whole), allowNegative);
}

void BinaryMetafileWriter::writeSizeAttribute(int elementCode, SpecificationMode mode, double value)
{
    const EncodedSize encoded = encodeSize(mode, value);
    writeAttribute(elementCode, encoded.bits, encoded.width);
}

void BinaryMetafileWriter::writeSizeAttribute(int elementCode, SpecificationMode mode, FixedPointReal value)
{
    const EncodedSize encoded = encodeSize(mode, value);
    writeAttribute(elementCode, encoded.bits, encoded.width);
}

void BinaryMetafileWriter::writeAttribute(int elementCode, std::uint64_t bits, int width)
{
    startElement(5, elementCode);
    writeUnsignedInt(bits, width);
    flushElement(Flush::Final);
    flushBuffer();
}

std::uint32_t BinaryMetafileWriter::colorComponentLimit() const
{
    return static_cast<std::uint32_t>((std::uint64_t{1} << m_colorPrecision) - 1);
}

std::uint32_t BinaryMetafileWriter::colorIndexLimit() const
{
    return static_cast<std::uint32_t>((std::uint64_t{1} << m_colorIndexPrecision) - 1);
}

void BinaryMetafileWriter::writeDirectColor(DirectColor color)
{
    writeUnsignedInt(color.red, m_colorPrecision);
    writeUnsignedInt(color.green, m_colorPrecision);
    writeUnsignedInt(color.blue, m_colorPrecision);
    if (color.black)
        writeUnsignedInt(*color.black, m_colorPrecision);
}

void BinaryMetafileWriter::writeVDCSignedInt(int xin)
{
    writeSignedIntPrecision(xin, m_vdcPrecision.integerWidth);
}

void BinaryMetafileWriter::writeSignedInt(int xin)
{
    writeSignedIntPrecision(xin, m_intPrecision);
}

void BinaryMetafileWriter::writeSignedIndex(int xin)
{
    writeSignedIntPrecision(xin, m_indexPrecision);
}

void BinaryMetafileWriter::writeColorIndex(std::uint32_t value)
{
    writeUnsignedInt(value, m_colorIndexPrecision);
}

void BinaryMetafileWriter::writeEnumeration(int value)
{
    writeSignedIntPrecision(value, 16);
}

void BinaryMetafileWriter::resetVdcPrecision()
{
    m_vdcPrecision = m_defaultVdcPrecision;
}

void BinaryMetafileWriter::noOp(const std::vector<std::uint8_t> &padding)
{
    startElement(0, No_Op);
    writeByteRange(reinterpret_cast<const char *>(padding.data()), padding.size());
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::beginMetafile(std::string_view identifier)
{
    startElement(0, (int) B_Mf);
    m_intPrecision = m_indexPrecision = m_namePrecision = 16;
    m_defaultVdcPrecision = {};
    resetVdcPrecision();
    m_colorPrecision = m_colorIndexPrecision = 8;
    m_realRepresentation = RealPrecision::Fixed;
    m_realWidth = m_scalingWidth = 32;
    resetMetafileDefaults();

    writeString(identifier);

    flushElement(Flush::Final);

    flushBuffer();
}

void BinaryMetafileWriter::endMetafile()
{
    /* put out the end metafile command */

    startElement(0, (int) E_Mf);
    flushElement(Flush::Final);

    /* flush out the buffer */

    flushBuffer();
}

void BinaryMetafileWriter::beginPicture(std::string_view identifier)
{
    startElement(0, (int) B_Pic);
    resetPictureModes();
    resetVdcPrecision();

    writeString(identifier);

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::writeName(int name)
{
    writeSignedIntPrecision(name, m_namePrecision);
}

Point<std::uint64_t> BinaryMetafileWriter::encodeVdcOperandPoint(const VdcPoint &point) const
{
    if (const Point<std::int64_t> *integer = std::get_if<Point<std::int64_t>>(&point))
    {
        requireVdcType(VdcType::Integer);
        const std::int64_t limit = signedIntegerLimit(m_vdcPrecision.integerWidth);
        if (integer->x < -limit || integer->x >= limit || integer->y < -limit || integer->y >= limit)
            throw std::out_of_range("Point exceeds VDC integer precision");
        return {static_cast<std::uint64_t>(integer->x), static_cast<std::uint64_t>(integer->y)};
    }
    requireVdcType(VdcType::Real);
    return encodeVdcPoint(std::get<RealVdcPoint>(point));
}

void BinaryMetafileWriter::writeSegmentMatrix(int elementCode, int name, const SegmentTransform &transform,
    std::optional<bool> applySegmentTransform)
{
    std::array<std::uint64_t, 4> linear;
    for (std::size_t i = 0; i < linear.size(); ++i)
    {
        const RealOperand &value = transform.linear[i];
        if (const double *number = std::get_if<double>(&value))
            linear[i] = encodeReal(*number);
        else
            linear[i] = encodeFixedPoint(std::get<FixedPointReal>(value));
    }
    const Point<std::uint64_t> translation = encodeVdcOperandPoint(transform.translation);
    const int width = m_vdcType == VdcType::Integer ? m_vdcPrecision.integerWidth : m_vdcPrecision.realWidth;
    startElement(8, elementCode);
    writeName(name);
    for (std::uint64_t value : linear)
        writeUnsignedInt(value, m_realWidth);
    writeUnsignedInt(translation.x, width);
    writeUnsignedInt(translation.y, width);
    if (applySegmentTransform)
        writeEnumeration(*applySegmentTransform ? 1 : 0);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::segmentTransformation(int name, const SegmentTransform &transform)
{
    validateSegmentAttribute(SegTran, name);
    writeSegmentMatrix(SegTran, name, transform, std::nullopt);
}

void BinaryMetafileWriter::segmentHighlighting(int name, bool highlighted)
{
    validateSegmentAttribute(SegHigl, name);
    startElement(8, SegHigl);
    writeName(name);
    writeEnumeration(highlighted ? 1 : 0);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::segmentDisplayPriority(int name, int priority)
{
    validateSegmentAttribute(SegDispPri, name);
    if (priority < 0)
        throw std::invalid_argument("Segment priority must be nonnegative");
    startElement(8, SegDispPri);
    writeName(name);
    writeSignedInt(priority);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::segmentPickPriority(int name, int priority)
{
    validateSegmentAttribute(SegPickPri, name);
    if (priority < 0)
        throw std::invalid_argument("Segment priority must be nonnegative");
    startElement(8, SegPickPri);
    writeName(name);
    writeSignedInt(priority);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::copySegment(int name, const SegmentTransform &transform, bool applySegmentTransform)
{
    validateCopiedSegment(name);
    writeSegmentMatrix(CopySeg, name, transform, applySegmentTransform);
}

void BinaryMetafileWriter::inheritanceFilter(const std::vector<InheritanceSelector> &selectors, InheritanceSource source)
{
    validateInheritanceFilter(selectors, source);
    startElement(8, InhFilter);
    for (InheritanceSelector selector : selectors)
        writeEnumeration(static_cast<int>(selector));
    writeEnumeration(static_cast<int>(source));
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::clipInheritance(ClipInheritance value)
{
    validateClipInheritance(value);
    startElement(8, ClipInh);
    writeEnumeration(static_cast<int>(value));
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::beginSegment(int name)
{
    validateSegmentName(name);
    startElement(0, B_Seg);
    writeName(name);
    flushElement(Flush::Final);
    flushBuffer();
    recordSegmentDefinition(name);
}

void BinaryMetafileWriter::endSegment()
{
    startElement(0, E_Seg);
    if (m_pictureState == PictureState::Outside)
        m_defaultVdcPrecision = m_vdcPrecision;
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::namePrecisionBinary(int width)
{
    if (!isSupportedBinaryIntegerWidth(width))
        throw std::invalid_argument("Invalid binary name precision");
    startElement(1, NamePrec);
    writeSignedInt(width);
    flushElement(Flush::Final);
    flushBuffer();
    m_namePrecision = width;
}

void BinaryMetafileWriter::namePrecisionClearText(int minimum, int maximum)
{
    throw std::logic_error("Clear-text name precision requires a clear-text writer");
}

void BinaryMetafileWriter::segmentPriorityExtent(int minimum, int maximum)
{
    if (minimum < 0 || maximum < minimum)
        throw std::invalid_argument("Invalid segment priority extent");
    startElement(1, SegPriExt);
    writeSignedInt(minimum);
    writeSignedInt(maximum);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::writeClippingMode(int elementCode, ClippingMode mode)
{
    const int ordinal = static_cast<int>(mode);
    if (ordinal < 0 || ordinal > 2)
        throw std::invalid_argument("Invalid clipping mode");
    startElement(3, elementCode);
    writeEnumeration(ordinal);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::lineClippingMode(ClippingMode mode)
{
    writeClippingMode(LineClipMode, mode);
}

void BinaryMetafileWriter::markerClippingMode(ClippingMode mode)
{
    writeClippingMode(MarkerClipMode, mode);
}

void BinaryMetafileWriter::edgeClippingMode(ClippingMode mode)
{
    writeClippingMode(EdgeClipMode, mode);
}

void BinaryMetafileWriter::auxiliaryColor(const ColorValue &color)
{
    validateColorOperand(color, m_modes.color == ColorMode::Indexed ? colorIndexLimit() : colorComponentLimit());
    startElement(3, AuxCol);
    writeColorOperand(color);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::transparency(bool enabled)
{
    startElement(3, Transp);
    writeEnumeration(enabled ? 1 : 0);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::transparentCellColor(bool enabled, const ColorValue &color)
{
    validateColorOperand(color, m_modes.color == ColorMode::Indexed ? colorIndexLimit() : colorComponentLimit());
    startElement(3, TranspCellColor);
    writeEnumeration(enabled ? 1 : 0);
    writeColorOperand(color);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::beginProtectionRegion(int index)
{
    if (index <= 0)
        throw std::invalid_argument("Protection region index must be positive");
    startElement(0, B_ProtRegion);
    writeSignedIndex(index);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::endProtectionRegion()
{
    startElement(0, E_ProtRegion);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::protectionRegionIndicator(int index, ProtectionRegionMode mode)
{
    const int ordinal = static_cast<int>(mode);
    if (index <= 0 || ordinal < 1 || ordinal > 3)
        throw std::invalid_argument("Invalid protection region indicator");
    startElement(3, ProtRegion);
    writeSignedIndex(index);
    writeSignedIndex(ordinal);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::beginCompoundLine()
{
    startElement(0, B_CompoundLine);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::endCompoundLine()
{
    startElement(0, E_CompoundLine);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::beginCompoundTextPath()
{
    startElement(0, B_CompoundTextPath);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::endCompoundTextPath()
{
    startElement(0, E_CompoundTextPath);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::generalizedTextPathMode(GeneralizedTextPathMode mode)
{
    const int ordinal = static_cast<int>(mode);
    if (ordinal < 0 || ordinal > 2)
        throw std::invalid_argument("Invalid generalized text path mode");
    startElement(3, GenTextMode);
    writeEnumeration(ordinal);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::savePrimitiveContext(int name)
{
    startElement(3, SavePrimCtx);
    writeName(name);
    flushElement(Flush::Final);
    flushBuffer();
    contextNames().insert(name);
}

void BinaryMetafileWriter::restorePrimitiveContext(int name)
{
    if (contextNames().count(name) == 0)
        throw std::logic_error("Primitive context was not saved in this scope");
    startElement(3, RestorePrimCtx);
    writeName(name);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::pickIdentifier(int name)
{
    startElement(5, PickId);
    writeName(name);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::beginFigure()
{
    startElement(0, B_Figure);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::endFigure()
{
    startElement(0, E_Figure);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::newRegion()
{
    startElement(3, NewRegion);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::connectingEdge()
{
    startElement(4, ConnectingEdge);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::beginPictureBody()
{
    startElement(0, B_Pic_Body);
    flushElement(Flush::Final);
    flushBuffer();
    m_applicationVdc.startPicture(m_vdcPrecision);
}

void BinaryMetafileWriter::endPicture()
{
    startElement(0, (int) E_Pic);

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::metafileVersion(int value)
{
    validateMetafileVersion(value);
    startElement(1, (int) MfVersion);

    writeSignedInt(value);

    flushElement(Flush::Final);
    flushBuffer();
    m_metafileVersion = value;
}

void BinaryMetafileWriter::metafileDescription(std::string_view value)
{
    startElement(1, MfDescrip);

    writeString(value);

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::vdcType(VdcType type)
{
    startElement(1, (int) cgm_class_1::vdcType);

    writeEnumeration((int) type);

    flushElement(Flush::Final);
    flushBuffer();
    m_vdcType = type;
}

void BinaryMetafileWriter::intPrecisionClearText(int min, int max)
{
    throw std::runtime_error("Unsupported method");
}

void BinaryMetafileWriter::intPrecisionBinary(int value)
{
    if (!isSupportedBinaryIntegerWidth(value))
    {
        throw std::invalid_argument("Integer precision can only be 8, 16, 24, or 32.");
    }

    startElement(1, (int) IntPrec);

    writeSignedInt(value);

    flushElement(Flush::Final);
    flushBuffer();
    m_intPrecision = value;
}

void BinaryMetafileWriter::realPrecisionClearText(float minReal, float maxReal, int digits)
{
    throw std::runtime_error("Unsupported method");
}

void BinaryMetafileWriter::writeRealPrecision(int elementClass, int elementCode, RealPrecision prec,
    int expWidth, int mantWidth)
{
    if (!isSupportedBinaryRealPrecision(prec, expWidth, mantWidth))
        throw std::invalid_argument("Unsupported binary real precision");

    startElement(elementClass, elementCode);
    writeEnumeration(static_cast<int>(prec));
    writeSignedInt(expWidth);
    writeSignedInt(mantWidth);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::realPrecisionBinary(RealPrecision prec, int expWidth, int mantWidth)
{
    writeRealPrecision(1, RealPrec, prec, expWidth, mantWidth);
    m_realRepresentation = prec;
    m_realWidth = expWidth + mantWidth;
    if (prec == RealPrecision::Floating)
    {
        m_scalingWidth = m_realWidth;
    }
}

void BinaryMetafileWriter::indexPrecisionClearText(int min, int max)
{
    throw std::runtime_error("Unsupported method");
}

void BinaryMetafileWriter::indexPrecisionBinary(int value)
{
    if (!isSupportedBinaryIntegerWidth(value))
    {
        throw std::invalid_argument("Index precision can only be 8, 16, 24, or 32.");
    }

    startElement(1, (int) IndexPrec);

    writeSignedInt(value);

    flushElement(Flush::Final);
    flushBuffer();
    m_indexPrecision = value;
}

void BinaryMetafileWriter::colorPrecisionClearText(int max)
{
    throw std::runtime_error("Unsupported method");
}

void BinaryMetafileWriter::colorPrecisionBinary(int value)
{
    if (!isSupportedBinaryIntegerWidth(value))
    {
        throw std::invalid_argument("Unsupported binary colour precision");
    }

    startElement(1, (int) ColPrec);

    writeSignedInt(value);
    m_colorPrecision = value;

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::colorIndexPrecisionClearText(int max)
{
    throw std::runtime_error("Unsupported method");
}

void BinaryMetafileWriter::colorIndexPrecisionBinary(int value)
{
    if (!isSupportedBinaryIntegerWidth(value))
    {
        throw std::invalid_argument("Color index precision must be 8, 16, 24, or 32");
    }

    startElement(1, (int) CIndPrec);

    writeSignedInt(value);
    m_colorIndexPrecision = value;

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::maximumColorIndex(int max)
{
    maximumColorIndex(ColorIndex{checkedColorValue(max)});
}

void BinaryMetafileWriter::maximumColorIndex(ColorIndex max)
{
    if (max.value > colorIndexLimit())
        throw std::out_of_range("Maximum colour index exceeds its precision");
    startElement(1, MaxCInd);
    writeColorIndex(max.value);
    flushElement(Flush::Final);
    flushBuffer();
    m_maximumColorIndex = max.value;
}

void BinaryMetafileWriter::colorValueExtent(int redMin, int redMax, int greenMin, int greenMax, int blueMin, int blueMax)
{
    colorValueExtent({checkedColorValue(redMin), checkedColorValue(greenMin), checkedColorValue(blueMin)},
        {checkedColorValue(redMax), checkedColorValue(greenMax), checkedColorValue(blueMax)});
}

void BinaryMetafileWriter::maximumVdcExtent(const VdcPoint &first, const VdcPoint &second)
{
    const Point<std::uint64_t> firstCorner = encodeVdcOperandPoint(first);
    const Point<std::uint64_t> secondCorner = encodeVdcOperandPoint(second);
    startElement(1, MaxVdcExt);
    const int width = m_vdcType == VdcType::Integer ? m_vdcPrecision.integerWidth : m_vdcPrecision.realWidth;
    writeUnsignedInt(firstCorner.x, width);
    writeUnsignedInt(firstCorner.y, width);
    writeUnsignedInt(secondCorner.x, width);
    writeUnsignedInt(secondCorner.y, width);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::applicationStructureDirectory(DirectoryLocationType type, const std::vector<ApplicationDirectoryEntry> &entries)
{
    const std::uint32_t limit = directoryLocationLimit(type);
    if (entries.empty())
        throw std::invalid_argument("Application structure directory requires at least one entry");
    for (const ApplicationDirectoryEntry &entry : entries)
        if (entry.location > limit)
            throw std::out_of_range("Application structure location exceeds the selected width");

    startElement(2, ApplicationDirectoryId);
    const int width = directoryLocationWidth(type);
    writeEnumeration(static_cast<int>(type));
    for (const ApplicationDirectoryEntry &entry : entries)
    {
        writeString(entry.identifier);
        writeUnsignedInt(entry.location, width);
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::pictureDirectory(DirectoryLocationType type, const std::vector<PictureDirectoryEntry> &entries)
{
    validatePictureDirectory(type, entries);
    startElement(1, PictureDirectoryId);
    const int width = directoryLocationWidth(type);
    writeEnumeration(static_cast<int>(type));
    for (const PictureDirectoryEntry &entry : entries)
    {
        writeString(entry.identifier);
        writeUnsignedInt(entry.pictureLocation, width);
        writeUnsignedInt(entry.applicationStructureDirectoryLocation, width);
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::colorCalibration(const ColorCalibration &calibration)
{
    if (!validColorCalibration(calibration, m_colorModel))
        throw std::invalid_argument("Calibration operands do not match the colour model");
    const std::size_t countLimit = static_cast<std::size_t>(signedIntegerLimit(m_intPrecision) - 1);
    if (calibration.lookupTables[0].size() > countLimit || calibration.gridLocations.size() > countLimit)
        throw std::out_of_range("Calibration count exceeds integer precision");
    const std::uint32_t componentLimit = colorComponentLimit();
    for (const auto &table : calibration.lookupTables)
        for (const std::array<std::uint32_t, 2> &entry : table)
            if (entry[0] > componentLimit || entry[1] > componentLimit)
                throw std::out_of_range("Calibration component exceeds colour precision");
    for (const DirectColor &location : calibration.gridLocations)
        validateDirectColor(location, componentLimit);

    std::vector<std::uint64_t> prefix;
    std::vector<std::uint64_t> grid;
    const auto encode = [this](const RealOperand &value) -> std::uint64_t {
        const double *number = std::get_if<double>(&value);
        return number ? encodeReal(*number) : encodeFixedPoint(std::get<FixedPointReal>(value));
    };
    for (const RealOperand &value : calibration.referenceWhite)
        prefix.push_back(encode(value));
    for (const RealOperand &value : calibration.matrix1)
        prefix.push_back(encode(value));
    for (const RealOperand &value : calibration.matrix2)
        prefix.push_back(encode(value));
    for (const std::array<RealOperand, 3> &point : calibration.gridValues)
        for (const RealOperand &value : point)
            grid.push_back(encode(value));

    startElement(1, ColorCalibrationId);
    writeSignedIndex(static_cast<int>(calibration.selection));
    for (std::uint64_t value : prefix)
        writeUnsignedInt(value, m_realWidth);
    writeSignedInt(static_cast<int>(calibration.lookupTables[0].size()));
    for (const auto &table : calibration.lookupTables)
        for (const std::array<std::uint32_t, 2> &entry : table)
            for (std::uint32_t value : entry)
                writeUnsignedInt(value, m_colorPrecision);
    writeSignedInt(static_cast<int>(calibration.gridLocations.size()));
    for (const DirectColor &value : calibration.gridLocations)
        writeDirectColor(value);
    for (std::uint64_t value : grid)
        writeUnsignedInt(value, m_realWidth);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::colorModel(ColorModel model)
{
    validateColorModel(model);
    startElement(1, ColorModelId);
    writeSignedIndex(static_cast<int>(model));
    flushElement(Flush::Final);
    flushBuffer();
    m_colorModel = model;
    m_hasColorModel = true;
}

void BinaryMetafileWriter::colorValueExtent(const std::array<ColorScaleOffset, 3> &components)
{
    if (colorExtentUsesComponents(m_colorModel))
        throw std::logic_error("The colour model requires minimum and maximum direct colours");
    std::array<std::uint64_t, 6> encoded;
    std::size_t position = 0;
    for (const ColorScaleOffset &component : components)
    {
        for (const RealOperand *operand : {&component.scale, &component.offset})
        {
            const double *number = std::get_if<double>(operand);
            encoded[position++] = number ? encodeReal(*number) : encodeFixedPoint(std::get<FixedPointReal>(*operand));
        }
    }
    startElement(1, CVExtent);
    for (std::uint64_t value : encoded)
        writeUnsignedInt(value, m_realWidth);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::colorValueExtent(DirectColor minimum, DirectColor maximum)
{
    if (!colorExtentUsesComponents(m_colorModel))
        throw std::logic_error("The colour model requires a scale and offset extent");
    validateDirectColor(minimum, colorComponentLimit());
    validateDirectColor(maximum, colorComponentLimit());
    startElement(1, CVExtent);
    writeDirectColor(minimum);
    writeDirectColor(maximum);
    flushElement(Flush::Final);
    flushBuffer();
    setColorExtent(minimum, maximum);
}

void BinaryMetafileWriter::metafileElementList()
{
    metafileElementList(element_list);
}

void BinaryMetafileWriter::metafileElementList(const std::vector<ElementId> &elements)
{
    metafileElementListEntries({elements.begin(), elements.end()});
}

void BinaryMetafileWriter::metafileElementListEntries(const std::vector<MetafileElementEntry> &entries)
{
    if (entries.size() >= static_cast<std::size_t>(signedIntegerLimit(m_intPrecision)))
        throw std::out_of_range("Element list count exceeds its binary integer precision");
    const int required = validateElementList(entries);

    startElement(1, MfElList);
    writeSignedInt(static_cast<int>(entries.size()));
    for (const MetafileElementEntry &entry : entries)
    {
        if (const ElementId *element = std::get_if<ElementId>(&entry))
        {
            writeSignedIndex(element->elementClass);
            writeSignedIndex(element->elementId);
        }
        else
        {
            writeSignedIndex(-1);
            writeSignedIndex(static_cast<int>(std::get<MetafileElementSet>(entry)));
        }
    }
    flushElement(Flush::Final);
    flushBuffer();
    m_requiredMetafileVersion = std::max(m_requiredMetafileVersion, required);
}

void BinaryMetafileWriter::metafileDefaultsReplacement(const std::function<void(MetafileWriter &)> &write)
{
    const VdcPrecision previous = m_vdcPrecision;
    std::string payload;
    try
    {
        payload = captureDefaults(write);
    }
    catch (...)
    {
        m_vdcPrecision = previous;
        throw;
    }
    m_defaultVdcPrecision = m_vdcPrecision;
    startElement(1, MfDefRep);
    writeByteRange(payload.data(), payload.size());
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::fontList(const std::vector<std::string> &fonts)
{
    startElement(1, FontList);
    for (const std::string &font : fonts)
        writeString(font);
    flushElement(Flush::Final);
    flushBuffer();
    m_fontCount = fonts.size();
}

void BinaryMetafileWriter::fontProperties(const std::vector<FontProperty> &properties)
{
    if (properties.empty())
        throw std::invalid_argument("At least one font property is required");
    std::vector<std::string> records;
    for (const FontProperty &property : properties)
    {
        if (!validFontProperty(property, m_fontCount))
            throw std::invalid_argument("Invalid font property or undefined font");
        if (property.indicator > signedIntegerLimit(m_indexPrecision) - 1
            || property.priority > signedIntegerLimit(m_intPrecision) - 1)
            throw std::out_of_range("Font property exceeds its precision");
        records.push_back(encodeStructuredDataRecord(property.value));
    }

    startElement(1, FontPropertiesId);
    for (std::size_t i = 0; i < properties.size(); ++i)
    {
        writeSignedIndex(static_cast<int>(properties[i].indicator));
        writeSignedInt(static_cast<int>(properties[i].priority));
        writeString(records[i]);
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::glyphMapping(const GlyphMapping &mapping)
{
    if (!validGlyphMapping(mapping, m_characterSetCount))
        throw std::invalid_argument("Invalid glyph mapping or character set index");
    if (mapping.characterSetIndex > signedIntegerLimit(m_indexPrecision) - 1
        || mapping.octetsPerCode > signedIntegerLimit(m_intPrecision) - 1)
        throw std::out_of_range("Glyph mapping exceeds its precision");

    StructuredDataRecord associations{{{SdrType::Unsigned8, {}}, {SdrType::Unsigned32, {}}}};
    for (const GlyphRun &run : mapping.runs)
    {
        associations.members[0].values.emplace_back(static_cast<std::uint64_t>(run.count));
        for (std::uint8_t byte : run.firstCode)
            associations.members[0].values.emplace_back(static_cast<std::uint64_t>(byte));
        associations.members[1].values.emplace_back(static_cast<std::uint64_t>(run.firstGlyph));
    }
    const std::string record = encodeStructuredDataRecord(associations);

    startElement(1, GlyphMappingId);
    writeSignedIndex(static_cast<int>(mapping.characterSetIndex));
    writeEnumeration(static_cast<int>(mapping.basisSet.type));
    writeString(mapping.basisSet.designation);
    writeSignedInt(static_cast<int>(mapping.octetsPerCode));
    writeSignedIndex(1);
    writeString(record);
    flushElement(Flush::Final);
    flushBuffer();
    m_glyphIndices.insert(mapping.characterSetIndex);
}

void BinaryMetafileWriter::characterSetList(const std::vector<CharacterSetDesignator> &sets)
{
    validateCharacterSetList(sets);
    if (!m_glyphIndices.empty() && static_cast<std::uint64_t>(*m_glyphIndices.begin()) <= sets.size())
        throw std::invalid_argument("Character set list overlaps a glyph mapping");
    startElement(1, CharList);
    for (const CharacterSetDesignator &set : sets)
    {
        writeEnumeration(static_cast<int>(set.type));
        writeString(set.designation);
    }
    flushElement(Flush::Final);
    flushBuffer();
    m_characterSetCount = sets.size();
}

void BinaryMetafileWriter::characterSetIndex(int index)
{
    if (index <= 0)
        throw std::invalid_argument("A character set index must be positive");
    writeIndexAttribute(CSetIndex, index);
}

void BinaryMetafileWriter::alternateCharacterSetIndex(int index)
{
    if (index <= 0)
        throw std::invalid_argument("A character set index must be positive");
    writeIndexAttribute(AltCSetIndex, index);
}

void BinaryMetafileWriter::characterCodingAnnouncer(CharCodeAnnouncer value)
{
    validateCharacterCoding(value);
    startElement(1, (int) CharAnnounce);

    writeEnumeration(static_cast<int>(value));

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::textRepresentation(int index, int fontIndex, TextPrecision precision, const RealOperand &expansion,
        const RealOperand &spacing, const ColorValue &color)
{
    const int ordinal = static_cast<int>(precision);
    if (index <= 0 || fontIndex <= 0 || ordinal < 0 || ordinal > 2 || isNegativeVdc(expansion))
        throw std::invalid_argument("Invalid text representation operand");
    validateColorOperand(color, m_modes.color == ColorMode::Indexed ? colorIndexLimit() : colorComponentLimit());
    if (index >= signedIntegerLimit(m_indexPrecision) || fontIndex >= signedIntegerLimit(m_indexPrecision))
        throw std::out_of_range("Bundle index exceeds index precision");
    const auto encode = [this](const RealOperand &value) {
        if (const double *real = std::get_if<double>(&value))
            return encodeReal(*real);
        return encodeFixedPoint(std::get<FixedPointReal>(value));
    };
    const std::uint64_t expansionBits = encode(expansion);
    const std::uint64_t spacingBits = encode(spacing);
    startElement(2, TRep);
    writeSignedIndex(index);
    writeSignedIndex(fontIndex);
    writeEnumeration(ordinal);
    writeUnsignedInt(expansionBits, m_realWidth);
    writeUnsignedInt(spacingBits, m_realWidth);
    writeColorOperand(color);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::fillRepresentation(int index, InteriorStyle style, const ColorValue &color, int hatchIndex, int patternIndex)
{
    const int ordinal = static_cast<int>(style);
    if (index <= 0 || patternIndex <= 0 || hatchIndex == 0 || ordinal < 0 || ordinal > maximumInteriorStyle(m_metafileVersion))
        throw std::invalid_argument("Invalid fill representation operand");
    validateColorOperand(color, m_modes.color == ColorMode::Indexed ? colorIndexLimit() : colorComponentLimit());
    const std::int64_t limit = signedIntegerLimit(m_indexPrecision);
    if (index >= limit || patternIndex >= limit || hatchIndex < -limit || hatchIndex >= limit)
        throw std::out_of_range("Fill representation index exceeds index precision");
    startElement(2, FRep);
    writeSignedIndex(index);
    writeEnumeration(ordinal);
    writeColorOperand(color);
    writeSignedIndex(hatchIndex);
    writeSignedIndex(patternIndex);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::lineRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color)
{
    writeBundleRepresentation(LRep, m_modes.lineWidth, bundleIndex, type, size, color);
}

void BinaryMetafileWriter::markerRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color)
{
    writeBundleRepresentation(MRep, m_modes.markerSize, bundleIndex, type, size, color);
}

void BinaryMetafileWriter::edgeRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color)
{
    writeBundleRepresentation(ERep, m_modes.edgeWidth, bundleIndex, type, size, color);
}

void BinaryMetafileWriter::deviceViewport(Point<int> first, Point<int> second)
{
    requireViewportReal(false);
    const std::int64_t limit = signedIntegerLimit(m_intPrecision);
    for (int coordinate : {first.x, first.y, second.x, second.y})
    {
        if (coordinate < -limit || coordinate >= limit)
            throw std::out_of_range("Viewport coordinate exceeds integer precision");
    }
    startElement(2, DevVP);
    for (int coordinate : {first.x, first.y, second.x, second.y})
        writeSignedInt(coordinate);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::deviceViewportReal(const RealViewportPoint &first, const RealViewportPoint &second)
{
    requireViewportReal(true);
    const auto encode = [this](const RealVdcCoordinate &value) -> std::uint64_t {
        if (const double *real = std::get_if<double>(&value))
            return encodeReal(*real);
        return encodeFixedPoint(std::get<FixedPointReal>(value));
    };
    const std::uint64_t operands[] = {encode(first.x), encode(first.y), encode(second.x), encode(second.y)};
    startElement(2, DevVP);
    for (const std::uint64_t operand : operands)
        writeUnsignedInt(operand, m_realWidth);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::deviceViewportSpecificationMode(DeviceViewportMode mode, double scaleFactor)
{
    viewportModeName(mode);
    const std::uint64_t scale = encodeFloatingPoint(scaleFactor, m_scalingWidth);
    startElement(2, DevVPMode);
    writeEnumeration(static_cast<int>(mode));
    writeUnsignedInt(scale, m_scalingWidth);
    flushElement(Flush::Final);
    flushBuffer();
    m_modes.viewport = mode;
}

void BinaryMetafileWriter::deviceViewportMapping(bool forceIsotropic, ViewportHorizontalAlignment horizontal,
        ViewportVerticalAlignment vertical)
{
    viewportHorizontalName(horizontal);
    viewportVerticalName(vertical);
    startElement(2, DevVPMap);
    writeEnumeration(forceIsotropic ? 1 : 0);
    writeEnumeration(static_cast<int>(horizontal));
    writeEnumeration(static_cast<int>(vertical));
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::scalingMode(ScalingMode mode, float value)
{
    const std::uint64_t factor = encodeFloatingPoint(value, m_scalingWidth);
    startElement(2, (int) ScalMode);

    writeEnumeration(static_cast<int>(mode));
    writeUnsignedInt(factor, m_scalingWidth);

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::colorSelectionMode(ColorMode mode)
{
    if (mode != ColorMode::Indexed && mode != ColorMode::Direct)
        throw std::invalid_argument("Invalid colour selection mode");
    startElement(2, ColSelMode);
    writeEnumeration(static_cast<int>(mode));
    flushElement(Flush::Final);
    flushBuffer();
    m_modes.color = mode;
}

void BinaryMetafileWriter::writeSizeMode(int elementCode, SpecificationMode mode)
{
    validateSizeMode(mode);
    startElement(2, elementCode);
    writeEnumeration(static_cast<int>(mode));
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::lineWidthSpecificationMode(SpecificationMode mode)
{
    writeSizeMode(LWidSpecMode, mode);
    m_modes.lineWidth = mode;
}

void BinaryMetafileWriter::markerSizeSpecificationMode(SpecificationMode mode)
{
    writeSizeMode(MarkSizSpecMode, mode);
    m_modes.markerSize = mode;
}

void BinaryMetafileWriter::edgeWidthSpecificationMode(SpecificationMode mode)
{
    writeSizeMode(EdWidSpecMode, mode);
    m_modes.edgeWidth = mode;
}

void BinaryMetafileWriter::vdcExtent(int llx, int lly, int urx, int ury)
{
    const Point<int> corners[]{{llx, lly}, {urx, ury}};
    writeIntegerPoints(2, cgm_class_2::vdcExtent, corners, 2);
}

void BinaryMetafileWriter::vdcExtentReal(const RealVdcPoint &first, const RealVdcPoint &second)
{
    const RealVdcPoint corners[]{first, second};
    writeRealPoints(2, cgm_class_2::vdcExtent, corners, 2);
}

void BinaryMetafileWriter::backgroundColor(int red, int green, int blue)
{
    backgroundColor({checkedColorValue(red), checkedColorValue(green), checkedColorValue(blue)});
}

void BinaryMetafileWriter::backgroundColor(DirectColor color)
{
    validateDirectColor(color, colorComponentLimit());
    startElement(2, BackCol);
    writeDirectColor(color);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::vdcIntegerPrecisionClearText(int min, int max)
{
    throw std::runtime_error("Unsupported");
}

void BinaryMetafileWriter::vdcIntegerPrecisionBinary(int value)
{
    if (!isSupportedBinaryVdcIntegerWidth(value))
    {
        throw std::invalid_argument("Unsupported binary VDC integer precision");
    }

    startElement(3, (int) vdcIntPrec);

    writeSignedInt(value);

    flushElement(Flush::Final);
    flushBuffer();
    m_vdcPrecision.integerWidth = value;
}

void BinaryMetafileWriter::vdcRealPrecisionBinary(RealPrecision prec, int expWidth, int mantWidth)
{
    writeRealPrecision(3, vdcRPrec, prec, expWidth, mantWidth);
    m_vdcPrecision.realRepresentation = prec;
    m_vdcPrecision.realWidth = expWidth + mantWidth;
}

void BinaryMetafileWriter::clipRectangle(int llx, int lly, int urx, int ury)
{
    const Point<int> corners[]{{llx, lly}, {urx, ury}};
    writeIntegerPoints(3, ClipRect, corners, 2);
}

void BinaryMetafileWriter::clipRectangleReal(const RealVdcPoint &first, const RealVdcPoint &second)
{
    const RealVdcPoint corners[]{first, second};
    writeRealPoints(3, ClipRect, corners, 2);
}

void BinaryMetafileWriter::clipIndicator(bool enabled)
{
    startElement(3, (int) ClipIndic);

    writeEnumeration(enabled ? 1 : 0);

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::validateIntegerVdc(int value) const
{
    const std::int64_t limit = signedIntegerLimit(m_vdcPrecision.integerWidth);
    if (value < -limit || value >= limit)
        throw std::out_of_range("Coordinate exceeds binary VDC integer precision");
}

Point<std::uint64_t> BinaryMetafileWriter::encodeVdcPoint(const RealVdcPoint &point) const
{
    return {encodeVdcReal(point.x), encodeVdcReal(point.y)};
}

void BinaryMetafileWriter::writeEncodedVdcPoint(const Point<std::uint64_t> &point)
{
    writeUnsignedInt(point.x, m_vdcPrecision.realWidth);
    writeUnsignedInt(point.y, m_vdcPrecision.realWidth);
}

void BinaryMetafileWriter::writeIntegerPoints(int elementClass, int elementCode,
    const Point<int> *points, std::size_t count,
    std::optional<int> radius, std::optional<ArcClosure> closure)
{
    if (closure)
        arcClosureName(*closure);
    requireVdcType(VdcType::Integer);
    if (radius)
    {
        if (*radius < 0)
            throw std::invalid_argument("Radius must be nonnegative");
        validateIntegerVdc(*radius);
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        validateIntegerVdc(points[i].x);
        validateIntegerVdc(points[i].y);
    }

    startElement(elementClass, elementCode);
    for (std::size_t i = 0; i < count; ++i)
    {
        writeVDCSignedInt(points[i].x);
        writeVDCSignedInt(points[i].y);
    }
    if (radius)
        writeVDCSignedInt(*radius);
    if (closure)
        writeEnumeration(static_cast<int>(*closure));
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::polyline(const std::vector<Point<int>> &points)
{
    writeIntegerPoints(4, PolyLine, points.data(), points.size());
}

void BinaryMetafileWriter::polylineReal(const std::vector<RealVdcPoint> &points)
{
    if (points.size() < 2)
        throw std::invalid_argument("A polyline requires at least two points");
    writeRealPoints(4, PolyLine, points.data(), points.size());
}

void BinaryMetafileWriter::writeRealPoints(int elementClass, int elementCode,
    const RealVdcPoint *points, std::size_t count,
    std::optional<RealVdcCoordinate> radius, std::optional<ArcClosure> closure)
{
    if (closure)
        arcClosureName(*closure);
    requireVdcType(VdcType::Real);

    std::optional<std::uint64_t> encodedRadius;
    if (radius)
    {
        if (isNegativeVdc(*radius))
            throw std::invalid_argument("Radius must be nonnegative");
        encodedRadius = encodeVdcReal(*radius);
    }
    std::vector<Point<std::uint64_t>> encoded;
    encoded.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
        encoded.push_back(encodeVdcPoint(points[i]));
    if (elementClass == 4)
    {
        const auto geometricPoint = [this](Point<std::uint64_t> point) {
            if (m_vdcPrecision.realRepresentation == RealPrecision::Floating)
            {
                // Treat both IEEE signs of zero as the same geometric coordinate.
                const std::uint64_t sign = std::uint64_t{1} << (m_vdcPrecision.realWidth - 1);
                if (point.x == sign)
                    point.x = 0;
                if (point.y == sign)
                    point.y = 0;
            }
            return point;
        };
        const bool ellipticalArc = elementCode == Ellip_Arc || elementCode == El_Arc_Close;
        if ((elementCode == C_Ellipse || ellipticalArc)
            && !distinctEllipsePoints(geometricPoint(encoded[0]), geometricPoint(encoded[1]), geometricPoint(encoded[2])))
            throw std::invalid_argument("Encoded ellipse points must be distinct");
        if (elementCode == Circ_Centre || elementCode == Circ_C_Close || elementCode == Circ_C_Reversed || ellipticalArc)
        {
            const std::size_t start = ellipticalArc ? 3 : 1;
            if (!nonzeroArcVectors(geometricPoint(encoded[start]), geometricPoint(encoded[start + 1])))
                throw std::invalid_argument("Arc vectors must remain nonzero at the active VDC precision");
        }
    }

    startElement(elementClass, elementCode);
    for (const Point<std::uint64_t> &point : encoded)
        writeEncodedVdcPoint(point);
    if (encodedRadius)
        writeUnsignedInt(*encodedRadius, m_vdcPrecision.realWidth);
    if (closure)
        writeEnumeration(static_cast<int>(*closure));

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::polymarker(const std::vector<Point<int>> &points)
{
    if (points.empty())
        throw std::invalid_argument("A polymarker requires at least one point");
    writeIntegerPoints(4, PolyMarker, points.data(), points.size());
}

void BinaryMetafileWriter::polymarkerReal(const std::vector<RealVdcPoint> &points)
{
    if (points.size() < 1)
        throw std::invalid_argument("A polymarker requires at least one point");
    writeRealPoints(4, PolyMarker, points.data(), points.size());
}

void BinaryMetafileWriter::text(Point<int> point, TextFlag flag, std::string_view text)
{
    requireVdcType(VdcType::Integer);
    validateIntegerVdc(point.x);
    validateIntegerVdc(point.y);
    validateTextFlag(flag);
    startElement(4, Text);
    writeVDCSignedInt(point.x);
    writeVDCSignedInt(point.y);
    writeTextTail(flag, text);
}

void BinaryMetafileWriter::textReal(const RealVdcPoint &point, TextFlag flag, std::string_view text)
{
    requireVdcType(VdcType::Real);
    const Point<std::uint64_t> encoded = encodeVdcPoint(point);
    validateTextFlag(flag);
    startElement(4, Text);
    writeEncodedVdcPoint(encoded);
    writeTextTail(flag, text);
}

void BinaryMetafileWriter::restrictedText(int width, int height, Point<int> position, TextFlag flag, std::string_view text)
{
    validateTextFlag(flag);
    requireVdcType(VdcType::Integer);
    if (width < 0 || height < 0)
        throw std::invalid_argument("Restricted text dimensions must be nonnegative");
    for (int operand : {width, height, position.x, position.y})
        validateIntegerVdc(operand);
    startElement(4, Rex_Text);
    for (int operand : {width, height, position.x, position.y})
        writeVDCSignedInt(operand);
    writeTextTail(flag, text);
}

void BinaryMetafileWriter::restrictedTextReal(const RealVdcCoordinate &width, const RealVdcCoordinate &height,
        const RealVdcPoint &position, TextFlag flag, std::string_view text)
{
    validateTextFlag(flag);
    requireVdcType(VdcType::Real);
    if (isNegativeVdc(width) || isNegativeVdc(height))
        throw std::invalid_argument("Restricted text dimensions must be nonnegative");
    const std::uint64_t encodedWidth = encodeVdcReal(width);
    const std::uint64_t encodedHeight = encodeVdcReal(height);
    const Point<std::uint64_t> point = encodeVdcPoint(position);
    startElement(4, Rex_Text);
    writeUnsignedInt(encodedWidth, m_vdcPrecision.realWidth);
    writeUnsignedInt(encodedHeight, m_vdcPrecision.realWidth);
    writeEncodedVdcPoint(point);
    writeTextTail(flag, text);
}

void BinaryMetafileWriter::appendText(TextFlag flag, std::string_view text)
{
    validateTextFlag(flag);
    if (flag == TextFlag::Final && !m_applications.finalAppendAllowed())
        throw std::logic_error("An application structure substring must leave text open");
    startElement(4, App_Text);
    writeTextTail(flag, text);
}

void BinaryMetafileWriter::writeTextTail(TextFlag flag, std::string_view text)
{
    writeEnumeration(static_cast<int>(flag));
    writeString(text);

    flushElement(Flush::Final);
    flushBuffer();
    m_textOpen = flag == TextFlag::NotFinal;
}

void BinaryMetafileWriter::polygon(const std::vector<Point<int>> &points)
{
    if (points.size() < 3)
        throw std::invalid_argument("A polygon requires at least three points");
    writeIntegerPoints(4, C_Polygon, points.data(), points.size());
}

void BinaryMetafileWriter::disjointPolyline(const std::vector<Point<int>> &endpoints)
{
    validateDisjointPointCount(endpoints.size());
    writeIntegerPoints(4, Dis_Poly, endpoints.data(), endpoints.size());
}

void BinaryMetafileWriter::disjointPolylineReal(const std::vector<RealVdcPoint> &endpoints)
{
    validateDisjointPointCount(endpoints.size());
    writeRealPoints(4, Dis_Poly, endpoints.data(), endpoints.size());
}

void BinaryMetafileWriter::polygonSet(const std::vector<PolygonVertex<int>> &vertices)
{
    requireVdcType(VdcType::Integer);
    validatePolygonVertexCount(vertices.size());
    for (const PolygonVertex<int> &vertex : vertices)
    {
        validateIntegerVdc(vertex.point.x);
        validateIntegerVdc(vertex.point.y);
        polygonEdgeName(vertex.edge);
    }
    startElement(4, Poly_Set);
    for (const PolygonVertex<int> &vertex : vertices)
    {
        writeVDCSignedInt(vertex.point.x);
        writeVDCSignedInt(vertex.point.y);
        writeEnumeration(static_cast<int>(vertex.edge));
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::polygonSetReal(const std::vector<PolygonVertex<RealVdcCoordinate>> &vertices)
{
    requireVdcType(VdcType::Real);
    validatePolygonVertexCount(vertices.size());
    std::vector<Point<std::uint64_t>> points;
    points.reserve(vertices.size());
    for (const PolygonVertex<RealVdcCoordinate> &vertex : vertices)
    {
        polygonEdgeName(vertex.edge);
        points.push_back(encodeVdcPoint(vertex.point));
    }
    startElement(4, Poly_Set);
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        writeEncodedVdcPoint(points[i]);
        writeEnumeration(static_cast<int>(vertices[i].edge));
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::circularArcThreePoint(Point<int> start, Point<int> intermediate, Point<int> end,
        std::optional<ArcClosure> closure)
{
    const Point<int> points[] = {start, intermediate, end};
    writeIntegerPoints(4, closure ? Circ_3_Close : Circ_3,
        points, std::size(points), std::nullopt, closure);
}

void BinaryMetafileWriter::circularArcCenterReversed(Point<int> center, Point<int> startVector, Point<int> endVector, int radius)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    const Point<int> points[] = {center, startVector, endVector};
    writeIntegerPoints(4, Circ_C_Reversed, points, std::size(points), radius);
}

void BinaryMetafileWriter::circularArcCenterReversedReal(const RealVdcPoint &center, const RealVdcPoint &startVector,
        const RealVdcPoint &endVector, const RealVdcCoordinate &radius)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    const RealVdcPoint points[] = {center, startVector, endVector};
    writeRealPoints(4, Circ_C_Reversed, points, std::size(points), radius);
}

void BinaryMetafileWriter::writeGdpHeader(int identifier, std::size_t count)
{
    const std::int64_t limit = signedIntegerLimit(m_intPrecision);
    if (identifier < -limit || identifier >= limit || count >= static_cast<std::size_t>(limit))
        throw std::out_of_range("GDP identifier or point count exceeds integer precision");
    startElement(4, Gen_D_Prim);
    writeSignedInt(identifier);
    writeSignedInt(static_cast<int>(count));
}

void BinaryMetafileWriter::writeGdpRecord(std::string_view record)
{
    writeString(record);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::generalizedDrawingPrimitive(int identifier, const std::vector<Point<int>> &points,
        std::string_view record)
{
    requireVdcType(VdcType::Integer);
    for (const Point<int> &point : points)
    {
        validateIntegerVdc(point.x);
        validateIntegerVdc(point.y);
    }
    writeGdpHeader(identifier, points.size());
    for (const Point<int> &point : points)
    {
        writeVDCSignedInt(point.x);
        writeVDCSignedInt(point.y);
    }
    writeGdpRecord(record);
}

void BinaryMetafileWriter::generalizedDrawingPrimitiveReal(int identifier, const std::vector<RealVdcPoint> &points,
        std::string_view record)
{
    requireVdcType(VdcType::Real);
    std::vector<Point<std::uint64_t>> encoded;
    encoded.reserve(points.size());
    for (const RealVdcPoint &point : points)
        encoded.push_back(encodeVdcPoint(point));
    writeGdpHeader(identifier, points.size());
    for (const Point<std::uint64_t> &point : encoded)
        writeEncodedVdcPoint(point);
    writeGdpRecord(record);
}

static void appendSdrUnsigned(std::string &result, std::uint64_t value, int width)
{
    for (int shift = width - 8; shift >= 0; shift -= 8)
        result.push_back(static_cast<char>((value >> shift) & 0xff));
}

static void appendSdrSigned(std::string &result, std::int64_t value, int width)
{
    const std::int64_t limit = signedIntegerLimit(width);
    if (value < -limit || value >= limit)
        throw std::out_of_range("SDR signed operand exceeds its precision");
    appendSdrUnsigned(result, static_cast<std::uint64_t>(value), width);
}

std::string BinaryMetafileWriter::encodeStructuredDataRecord(const StructuredDataRecord &record) const
{
    try
    {
        return encodeSdr(record, 0);
    }
    catch (const std::bad_variant_access &)
    {
        throw std::invalid_argument("SDR value does not match its member type");
    }
}

std::string BinaryMetafileWriter::encodeSdr(const StructuredDataRecord &record, std::size_t depth) const
{
    if (depth >= maxSdrDepth)
        throw std::length_error("SDR nesting limit exceeded");
    std::string result;
    for (const SdrMember &member : record.members)
    {
        if (member.values.size() >= static_cast<std::uint64_t>(signedIntegerLimit(m_intPrecision)))
            throw std::length_error("SDR count exceeds integer precision");
        if (static_cast<int>(member.type) < 1 || static_cast<int>(member.type) > 22 || static_cast<int>(member.type) == 7)
            throw std::invalid_argument("Invalid SDR member type");
        appendSdrSigned(result, static_cast<int>(member.type), m_indexPrecision);
        appendSdrSigned(result, static_cast<std::int64_t>(member.values.size()), m_intPrecision);
        for (const SdrValue &value : member.values)
        {
            appendSdrOperand(result, member.type, value, depth);
            if (result.size() > maxSdrBytes)
                throw std::length_error("SDR byte limit exceeded");
        }
        if (result.size() > maxSdrBytes)
            throw std::length_error("SDR byte limit exceeded");
    }
    return result;
}

void BinaryMetafileWriter::appendSdrOperand(std::string &result, SdrType type, const SdrValue &value, std::size_t depth) const
{
    const auto signedValue = [&result, &value](int width) {
        appendSdrSigned(result, std::get<std::int64_t>(value), width);
    };
    const auto unsignedValue = [&result, &value](int width) {
        const std::uint64_t number = std::get<std::uint64_t>(value);
        if (number >= (std::uint64_t{1} << width))
            throw std::out_of_range("SDR unsigned operand exceeds its precision");
        appendSdrUnsigned(result, number, width);
    };
    const auto real = [this, &result, &value](bool vdc) {
        const RealOperand &operand = std::get<RealOperand>(value);
        const std::uint64_t bits = std::visit([this, vdc](auto number) {
            if (vdc)
                return encodeVdcReal(number);
            if constexpr (std::is_same_v<decltype(number), FixedPointReal>)
                return encodeFixedPoint(number);
            else
                return encodeReal(number);
        }, operand);
        appendSdrUnsigned(result, bits, vdc ? m_vdcPrecision.realWidth : m_realWidth);
    };
    const auto string = [&result](std::string_view text) {
        if (text.size() > maxSdrBytes - std::min(result.size(), maxSdrBytes))
            throw std::length_error("SDR byte limit exceeded");
        writeBinaryStringPayload(text, [&result](std::string_view bytes) { result.append(bytes); });
    };

    switch (type)
    {
    case SdrType::Record:
    {
        const std::shared_ptr<const StructuredDataRecord> &nested = std::get<std::shared_ptr<const StructuredDataRecord>>(value);
        if (!nested)
            throw std::invalid_argument("An SDR operand requires a record");
        string(encodeSdr(*nested, depth + 1));
        break;
    }
    case SdrType::ColorIndex:
    {
        const ColorIndex index = std::get<ColorIndex>(value);
        validateColorIndex(index, colorIndexLimit());
        appendSdrUnsigned(result, index.value, m_colorIndexPrecision);
        break;
    }
    case SdrType::DirectColor:
    {
        const DirectColor color = std::get<DirectColor>(value);
        validateDirectColor(color, colorComponentLimit());
        for (std::uint32_t component : {color.red, color.green, color.blue})
            appendSdrUnsigned(result, component, m_colorPrecision);
        if (color.black)
            appendSdrUnsigned(result, *color.black, m_colorPrecision);
        break;
    }
    case SdrType::Name: signedValue(m_namePrecision); break;
    case SdrType::Enumeration: signedValue(16); break;
    case SdrType::Integer: signedValue(m_intPrecision); break;
    case SdrType::Integer8: signedValue(8); break;
    case SdrType::Integer16: signedValue(16); break;
    case SdrType::Integer32: signedValue(32); break;
    case SdrType::Index: signedValue(m_indexPrecision); break;
    case SdrType::Real: real(false); break;
    case SdrType::String:
    case SdrType::FixedString: string(std::get<std::string>(value)); break;
    case SdrType::ViewportCoordinate:
        if (m_modes.viewport == DeviceViewportMode::Fraction)
            real(false);
        else
            signedValue(m_intPrecision);
        break;
    case SdrType::Vdc:
        if (m_vdcType == VdcType::Real)
            real(true);
        else
            signedValue(m_vdcPrecision.integerWidth);
        break;
    case SdrType::ColorComponent: unsignedValue(m_colorPrecision); break;
    case SdrType::Unsigned8: unsignedValue(8); break;
    case SdrType::Unsigned16: unsignedValue(16); break;
    case SdrType::Unsigned32: unsignedValue(32); break;
    default: throw std::invalid_argument("SDR operand requires element-specific framing");
    }
}

void BinaryMetafileWriter::escape(int identifier, std::string_view record)
{
    startElement(6, C_Escape);
    writeSignedInt(identifier);
    writeString(record);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::message(MessageAction action, std::string_view text)
{
    validateMessageAction(action);
    startElement(7, Message);
    writeEnumeration(static_cast<int>(action));
    writeString(text);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::applicationData(int identifier, std::string_view record)
{
    startElement(7, Ap_Data);
    writeSignedInt(identifier);
    writeString(record);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::circularArcCenter(Point<int> center, Point<int> startVector, Point<int> endVector,
        int radius, std::optional<ArcClosure> closure)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    const Point<int> points[] = {center, startVector, endVector};
    writeIntegerPoints(4, closure ? Circ_C_Close : Circ_Centre,
        points, std::size(points), radius, closure);
}

void BinaryMetafileWriter::ellipticalArc(Point<int> center, Point<int> firstAxis, Point<int> secondAxis,
        Point<int> startVector, Point<int> endVector, std::optional<ArcClosure> closure)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    if (!distinctEllipsePoints(center, firstAxis, secondAxis))
        throw std::invalid_argument("Ellipse points must be distinct");
    const Point<int> points[] = {center, firstAxis, secondAxis, startVector, endVector};
    writeIntegerPoints(4, closure ? El_Arc_Close : Ellip_Arc,
        points, std::size(points), std::nullopt, closure);
}

void BinaryMetafileWriter::circularArcThreePointReal(const RealVdcPoint & start, const RealVdcPoint & intermediate, const RealVdcPoint & end,
        std::optional<ArcClosure> closure)
{
    const RealVdcPoint points[] = {start, intermediate, end};
    writeRealPoints(4, closure ? Circ_3_Close : Circ_3,
        points, std::size(points), std::nullopt, closure);
}

void BinaryMetafileWriter::circularArcCenterReal(const RealVdcPoint & center, const RealVdcPoint & startVector, const RealVdcPoint & endVector,
        const RealVdcCoordinate &radius, std::optional<ArcClosure> closure)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    const RealVdcPoint points[] = {center, startVector, endVector};
    writeRealPoints(4, closure ? Circ_C_Close : Circ_Centre,
        points, std::size(points), radius, closure);
}

void BinaryMetafileWriter::ellipticalArcReal(const RealVdcPoint & center, const RealVdcPoint & firstAxis, const RealVdcPoint & secondAxis,
        const RealVdcPoint & startVector, const RealVdcPoint & endVector, std::optional<ArcClosure> closure)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    if (!distinctEllipsePoints(center, firstAxis, secondAxis))
        throw std::invalid_argument("Ellipse points must be distinct");
    const RealVdcPoint points[] = {center, firstAxis, secondAxis, startVector, endVector};
    writeRealPoints(4, closure ? El_Arc_Close : Ellip_Arc,
        points, std::size(points), std::nullopt, closure);
}

void BinaryMetafileWriter::writeSpline(int id, const SplineCurve &curve, const std::vector<RealOperand> &weights)
{
    if (!validSpline(curve, id == NurbId, weights))
        throw std::invalid_argument("Invalid spline counts, knots, or parameter interval");
    if (curve.controlPoints.size() > static_cast<std::size_t>(signedIntegerLimit(m_intPrecision) - 1))
        throw std::out_of_range("Spline count exceeds integer precision");
    std::vector<Point<std::uint64_t>> encoded;
    for (const VdcPoint &point : curve.controlPoints)
        encoded.push_back(encodeVdcOperandPoint(point));
    std::vector<std::uint64_t> knots;
    std::vector<std::uint64_t> encodedWeights;
    const auto real = [this](const RealOperand &value) {
        const double *number = std::get_if<double>(&value);
        return number ? encodeReal(*number) : encodeFixedPoint(std::get<FixedPointReal>(value));
    };
    for (const RealOperand &knot : curve.knots)
        knots.push_back(real(knot));
    knots.push_back(real(curve.start));
    knots.push_back(real(curve.end));
    for (const RealOperand &weight : weights)
        encodedWeights.push_back(real(weight));

    startElement(4, id);
    writeSignedInt(curve.order);
    writeSignedInt(static_cast<int>(encoded.size()));
    const int width = m_vdcType == VdcType::Integer ? m_vdcPrecision.integerWidth : m_vdcPrecision.realWidth;
    for (const Point<std::uint64_t> &point : encoded)
    {
        writeUnsignedInt(point.x, width);
        writeUnsignedInt(point.y, width);
    }
    for (std::uint64_t value : knots)
        writeUnsignedInt(value, m_realWidth);
    for (std::uint64_t value : encodedWeights)
        writeUnsignedInt(value, m_realWidth);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::nonUniformBSpline(const SplineCurve &curve)
{
    writeSpline(NubId, curve, {});
}

void BinaryMetafileWriter::nonUniformRationalBSpline(const SplineCurve &curve, const std::vector<RealOperand> &weights)
{
    writeSpline(NurbId, curve, weights);
}

void BinaryMetafileWriter::polyBezier(BezierContinuity continuity, const std::vector<VdcPoint> &points)
{
    if (!validBezier(continuity, points.size()))
        throw std::invalid_argument("Point count does not match Bezier continuity");
    std::vector<Point<std::uint64_t>> encoded;
    for (const VdcPoint &point : points)
        encoded.push_back(encodeVdcOperandPoint(point));

    startElement(4, PolyBezierId);
    writeSignedIndex(static_cast<int>(continuity));
    const int width = m_vdcType == VdcType::Integer ? m_vdcPrecision.integerWidth : m_vdcPrecision.realWidth;
    for (const Point<std::uint64_t> &point : encoded)
    {
        writeUnsignedInt(point.x, width);
        writeUnsignedInt(point.y, width);
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::symbolLibraryList(const std::vector<std::string> &libraries)
{
    if (libraries.empty())
        throw std::invalid_argument("A symbol library list must have at least one name");
    startElement(1, SymbolLibraryListId);
    for (const std::string &library : libraries)
        writeString(library);
    flushElement(Flush::Final);
    flushBuffer();
    m_symbolLibraryCount = libraries.size();
}

void BinaryMetafileWriter::symbolLibraryIndex(int index)
{
    if (index <= 0 || static_cast<std::size_t>(index) > m_symbolLibraryCount || index >= signedIntegerLimit(m_indexPrecision))
        throw std::out_of_range("Symbol library index does not name a declared library");
    startElement(5, SymbolLibIndex);
    writeSignedIndex(index);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::symbolColor(const ColorValue &color)
{
    writeColorAttribute(SymbolColorId, color);
}

void BinaryMetafileWriter::symbolSize(SymbolScale scale, const NumericOperand &height, const NumericOperand &width)
{
    const int ordinal = static_cast<int>(scale);
    if (ordinal < 0 || ordinal > 2 || !positiveVdc(height) || !positiveVdc(width))
        throw std::invalid_argument("Invalid symbol scale or dimensions");
    const Point<std::uint64_t> encoded = encodeVdcOperandPoint(vdcPair(height, width));
    startElement(5, SymbolSizeId);
    writeEnumeration(ordinal);
    const int precision = m_vdcType == VdcType::Integer ? m_vdcPrecision.integerWidth : m_vdcPrecision.realWidth;
    writeUnsignedInt(encoded.x, precision);
    writeUnsignedInt(encoded.y, precision);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::symbolOrientation(const VdcPoint &up, const VdcPoint &base)
{
    if (!validSymbolOrientation(up, base))
        throw std::invalid_argument("Symbol orientation requires non-collinear vectors");
    const Point<std::uint64_t> first = encodeVdcOperandPoint(up);
    const Point<std::uint64_t> second = encodeVdcOperandPoint(base);
    startElement(5, SymbolOrientationId);
    const int width = m_vdcType == VdcType::Integer ? m_vdcPrecision.integerWidth : m_vdcPrecision.realWidth;
    writeUnsignedInt(first.x, width);
    writeUnsignedInt(first.y, width);
    writeUnsignedInt(second.x, width);
    writeUnsignedInt(second.y, width);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::polySymbol(int index, const std::vector<VdcPoint> &positions)
{
    if (index <= 0 || index >= signedIntegerLimit(m_indexPrecision) || positions.empty())
        throw std::invalid_argument("Symbols require a positive index and at least one position");
    std::vector<Point<std::uint64_t>> encoded;
    for (const VdcPoint &point : positions)
        encoded.push_back(encodeVdcOperandPoint(point));

    startElement(4, PolySymbolId);
    writeSignedIndex(index);
    const int width = m_vdcType == VdcType::Integer ? m_vdcPrecision.integerWidth : m_vdcPrecision.realWidth;
    for (const Point<std::uint64_t> &point : encoded)
    {
        writeUnsignedInt(point.x, width);
        writeUnsignedInt(point.y, width);
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::beginTileArray(const TileArrayDefinition &definition)
{
    if (!validTileArray(definition))
        throw std::invalid_argument("Invalid tile array directions, sizes, or image bounds");
    const TileArrayAxis &path = definition.path;
    const TileArrayAxis &line = definition.line;
    const std::array<std::int64_t, 8> integers{path.tiles, line.tiles, path.cellsPerTile, line.cellsPerTile,
        path.imageOffset, line.imageOffset, path.imageCells, line.imageCells};
    for (std::int64_t number : integers)
        if (number >= signedIntegerLimit(m_intPrecision))
            throw std::out_of_range("Tile array geometry exceeds integer precision");
    const Point<std::uint64_t> position = encodeVdcOperandPoint(definition.position);
    const auto encode = [this](const RealOperand &value) {
        const double *number = std::get_if<double>(&value);
        return number ? encodeReal(*number) : encodeFixedPoint(std::get<FixedPointReal>(value));
    };
    const std::uint64_t pathSize = encode(path.cellSize);
    const std::uint64_t lineSize = encode(line.cellSize);

    startElement(0, B_TileArray);
    const int width = m_vdcType == VdcType::Integer ? m_vdcPrecision.integerWidth : m_vdcPrecision.realWidth;
    writeUnsignedInt(position.x, width);
    writeUnsignedInt(position.y, width);
    writeEnumeration(static_cast<int>(definition.pathDirection));
    writeEnumeration(static_cast<int>(definition.lineDirection));
    for (std::size_t i = 0; i < 4; ++i)
        writeSignedInt(static_cast<int>(integers[i]));
    writeUnsignedInt(pathSize, m_realWidth);
    writeUnsignedInt(lineSize, m_realWidth);
    for (std::size_t i = 4; i < integers.size(); ++i)
        writeSignedInt(static_cast<int>(integers[i]));
    flushElement(Flush::Final);
    flushBuffer();
    m_tileArray = definition;
    m_tilesRemaining = tileArrayCount(definition);
}

void BinaryMetafileWriter::endTileArray()
{
    startElement(0, E_TileArray);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::bitonalTile(const BitonalTile &tile)
{
    writeTile(BitonalTileId, tile.payload, 0, &tile);
}

void BinaryMetafileWriter::tile(const ColorTile &tile)
{
    writeTile(TileId, tile.payload, tile.localColorPrecision, nullptr);
}

void BinaryMetafileWriter::writeTile(int id, const TilePayload &payload, std::int64_t precision, const BitonalTile *bitonal)
{
    if (!m_tileArray || m_tilesRemaining == 0)
        throw std::logic_error("Tile requires an open array with unused positions");
    const int method = static_cast<int>(payload.compression);
    const std::int64_t integerLimit = signedIntegerLimit(m_intPrecision);
    if (method >= signedIntegerLimit(m_indexPrecision) || payload.rowPadding >= integerLimit
        || precision < -integerLimit || precision >= integerLimit)
        throw std::out_of_range("Tile metadata exceeds binary precision");
    TileColorFormat format{1, 1, 1};
    if (!bitonal && !isRegisteredTileCompression(payload.compression))
    {
        if (precision < 0)
            throw std::invalid_argument("Negative tile colour precision");
        const bool indexed = m_modes.color == ColorMode::Indexed;
        format = {static_cast<unsigned>(rasterWidth(static_cast<std::uint32_t>(precision))),
            indexed ? 1u : static_cast<unsigned>(directColorComponentCount(m_colorModel)),
            indexed ? m_maximumColorIndex.value_or(UINT32_MAX) : UINT32_MAX};
    }
    validateTilePayload(payload, *m_tileArray, format, 1);
    if (bitonal)
    {
        const std::uint32_t limit = m_modes.color == ColorMode::Indexed ? colorIndexLimit() : colorComponentLimit();
        validateColorOperand(bitonal->background, limit);
        validateColorOperand(bitonal->foreground, limit);
    }
    const std::string parameters = encodeStructuredDataRecord(payload.parameters);

    startElement(4, id);
    writeSignedIndex(method);
    writeSignedInt(static_cast<int>(payload.rowPadding));
    if (bitonal)
    {
        writeColorOperand(bitonal->background);
        writeColorOperand(bitonal->foreground);
    }
    else
        writeSignedInt(static_cast<int>(precision));
    writeString(parameters);
    if (!payload.cells.bytes.empty())
        writeByteRange(reinterpret_cast<const char *>(payload.cells.bytes.data()), payload.cells.bytes.size());
    if (payload.cells.bytes.size() % 2)
        writeByte(0);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::beginApplicationStructure(std::string_view identifier, std::string_view type,
    ApplicationInheritance inheritance)
{
    if (!m_applications.canBegin(identifier, type, inheritance))
        throw std::invalid_argument("Invalid application structure identity or inheritance");
    startElement(0, B_Application);
    writeString(identifier);
    writeString(type);
    writeEnumeration(static_cast<int>(inheritance));
    flushElement(Flush::Final);
    flushBuffer();
    m_applications.begin(identifier, type, inheritance, m_textOpen);
    m_applicationModes.begin(m_applications.current(), m_modes);
    m_applicationVdc.begin(m_applications.current(), m_vdcPrecision);
}

void BinaryMetafileWriter::applicationStructureAttribute(std::string_view type, const StructuredDataRecord &record)
{
    const std::string payload = encodeStructuredDataRecord(record);
    startElement(9, ApplicationAttributeId);
    writeString(type);
    writeString(payload);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::beginApplicationStructureBody()
{
    startElement(0, B_ApplicationBody);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::endApplicationStructure()
{
    startElement(0, E_Application);
    flushElement(Flush::Final);
    flushBuffer();
    m_applicationVdc.end(m_applications.current(), m_vdcPrecision);
    m_applicationModes.end(m_applications.current(), m_modes);
    m_applications.end();
}

void BinaryMetafileWriter::writeConic(int id, std::initializer_list<VdcPoint> points)
{
    if (!validConicPoints(points))
        throw std::invalid_argument("Invalid conic points or direction vectors");
    std::vector<Point<std::uint64_t>> encoded;
    for (const VdcPoint &point : points)
        encoded.push_back(encodeVdcOperandPoint(point));

    startElement(4, id);
    const int width = m_vdcType == VdcType::Integer ? m_vdcPrecision.integerWidth : m_vdcPrecision.realWidth;
    for (const Point<std::uint64_t> &point : encoded)
    {
        writeUnsignedInt(point.x, width);
        writeUnsignedInt(point.y, width);
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::hyperbolicArc(const VdcPoint &center, const VdcPoint &transverse,
    const VdcPoint &conjugate, const VdcPoint &startVector, const VdcPoint &endVector)
{
    writeConic(HyperbolicArcId, {center, transverse, conjugate, startVector, endVector});
}

void BinaryMetafileWriter::parabolicArc(const VdcPoint &tangentIntersection, const VdcPoint &start, const VdcPoint &end)
{
    writeConic(ParabolicArcId, {tangentIntersection, start, end});
}

void BinaryMetafileWriter::rectangle(Point<int> first, Point<int> second)
{
    const Point<int> points[] = {first, second};
    writeIntegerPoints(4, C_Rectangle, points, std::size(points));
}

void BinaryMetafileWriter::rectangleReal(const RealVdcPoint &first, const RealVdcPoint &second)
{
    const RealVdcPoint points[] = {first, second};
    writeRealPoints(4, C_Rectangle, points, std::size(points));
}

void BinaryMetafileWriter::circle(Point<int> center, int radius)
{
    writeIntegerPoints(4, Cgm_Circle, &center, 1, radius);
}

void BinaryMetafileWriter::circleReal(const RealVdcPoint &center, const RealVdcCoordinate &radius)
{
    writeRealPoints(4, Cgm_Circle, &center, 1, radius);
}

void BinaryMetafileWriter::ellipse(Point<int> center, Point<int> firstAxis, Point<int> secondAxis)
{
    if (!distinctEllipsePoints(center, firstAxis, secondAxis))
        throw std::invalid_argument("Ellipse points must be distinct");
    const Point<int> points[] = {center, firstAxis, secondAxis};
    writeIntegerPoints(4, C_Ellipse, points, std::size(points));
}

void BinaryMetafileWriter::ellipseReal(const RealVdcPoint &center, const RealVdcPoint &firstAxis, const RealVdcPoint &secondAxis)
{
    if (!distinctEllipsePoints(center, firstAxis, secondAxis))
        throw std::invalid_argument("Ellipse points must be distinct");
    const RealVdcPoint points[] = {center, firstAxis, secondAxis};
    writeRealPoints(4, C_Ellipse, points, std::size(points));
}

void BinaryMetafileWriter::polygonReal(const std::vector<RealVdcPoint> &points)
{
    if (points.size() < 3)
        throw std::invalid_argument("A polygon requires at least three points");
    writeRealPoints(4, C_Polygon, points.data(), points.size());
}

int BinaryMetafileWriter::rasterWidth(std::uint32_t localPrecision) const
{
    if (localPrecision != 0 && !isRasterWidth(localPrecision))
        throw std::invalid_argument("Unsupported binary local colour precision");
    if (localPrecision != 0)
        return static_cast<int>(localPrecision);
    return m_modes.color == ColorMode::Indexed ? m_colorIndexPrecision : m_colorPrecision;
}

void BinaryMetafileWriter::validateRasterInteger(int value) const
{
    if (value >= signedIntegerLimit(m_intPrecision))
        throw std::out_of_range("Raster operand exceeds the active integer precision");
}

BinaryMetafileWriter::EncodedCellOrigins BinaryMetafileWriter::encodeCellOrigins(
    Point<int> p, Point<int> q, Point<int> r) const
{
    requireVdcType(VdcType::Integer);
    EncodedCellOrigins origins{};
    std::size_t position = 0;
    for (Point<int> point : {p, q, r})
    {
        validateIntegerVdc(point.x);
        validateIntegerVdc(point.y);
        origins[position++] = {static_cast<std::uint64_t>(point.x), static_cast<std::uint64_t>(point.y)};
    }
    return origins;
}

BinaryMetafileWriter::EncodedCellOrigins BinaryMetafileWriter::encodeCellOrigins(
    const RealVdcPoint &p, const RealVdcPoint &q, const RealVdcPoint &r) const
{
    requireVdcType(VdcType::Real);
    return {encodeVdcPoint(p), encodeVdcPoint(q), encodeVdcPoint(r)};
}

void BinaryMetafileWriter::writeCellHeader(const EncodedCellOrigins &origins,
    int columns, int rows, std::uint32_t localPrecision, int representation)
{
    validateRasterInteger(columns);
    validateRasterInteger(rows);
    const int width = m_vdcType == VdcType::Integer ? m_vdcPrecision.integerWidth : m_vdcPrecision.realWidth;
    startElement(4, (int) Cell_Array);
    for (const Point<std::uint64_t> &origin : origins)
    {
        writeUnsignedInt(origin.x, width);
        writeUnsignedInt(origin.y, width);
    }
    writeRasterDimensions(columns, rows, localPrecision);
    writeEnumeration(representation);
    if (m_cmdIndex % 2 != 0)
        writeByte(0);
}

void BinaryMetafileWriter::writeRasterDimensions(int columns, int rows, std::uint32_t localPrecision)
{
    writeSignedInt(columns);
    writeSignedInt(rows);
    writeSignedInt(static_cast<int>(localPrecision));
}

int BinaryMetafileWriter::validatePackedRaster(const ColorGrid &grid) const
{
    const int width = rasterWidth(grid.localPrecision);
    if (gridCellCount(grid.columns, grid.rows) != grid.cells.size())
        throw std::invalid_argument("Invalid raster dimensions or data");
    for (const ColorValue &color : grid.cells)
        validateColorOperand(color, rasterLimit(width));
    return width;
}

void BinaryMetafileWriter::writePackedCellArray(const EncodedCellOrigins &origins,
    const ColorGrid &grid, bool padFinalRow)
{
    const int width = validatePackedRaster(grid);

    writeCellHeader(origins, grid.columns, grid.rows, grid.localPrecision, 1);
    RasterBitWriter bits([this](unsigned int octet) { writeByte(octet); });
    std::size_t position = 0;
    for (int row = 0; row < grid.rows; ++row)
    {
        for (int column = 0; column < grid.columns; ++column)
            bits.writeColor(grid.cells[position++], width);
        bits.finishRow(padFinalRow || row != grid.rows - 1);
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::cellArrayRuns(Point<int> p, Point<int> q, Point<int> r, const ColorRunGrid &grid)
{
    writeCellRuns(encodeCellOrigins(p, q, r), grid);
}

void BinaryMetafileWriter::cellArrayRunsReal(const RealVdcPoint &p, const RealVdcPoint &q,
    const RealVdcPoint &r, const ColorRunGrid &grid)
{
    writeCellRuns(encodeCellOrigins(p, q, r), grid);
}

void BinaryMetafileWriter::writeCellRuns(const EncodedCellOrigins &origins, const ColorRunGrid &grid)
{
    const int width = rasterWidth(grid.localPrecision);
    if (!gridCellCount(grid.columns, grid.rows) || grid.runs.size() != static_cast<std::size_t>(grid.rows))
        throw std::invalid_argument("Invalid run-length cell array dimensions");
    for (const std::vector<ColorRun> &row : grid.runs)
    {
        int remaining = grid.columns;
        for (const ColorRun &run : row)
        {
            if (run.count <= 0 || run.count > remaining)
                throw std::invalid_argument("Invalid cell run count");
            remaining -= run.count;
            validateColorOperand(run.color, rasterLimit(width));
        }
        if (remaining != 0)
            throw std::invalid_argument("Cell runs do not fill their row");
    }

    writeCellHeader(origins, grid.columns, grid.rows, grid.localPrecision, 0);
    RasterBitWriter bits([this](unsigned int octet) { writeByte(octet); });
    for (int row = 0; row < grid.rows; ++row)
    {
        for (const ColorRun &run : grid.runs[row])
        {
            bits.write(run.count, m_intPrecision);
            bits.writeColor(run.color, width);
        }
        bits.finishRow(row != grid.rows - 1);
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::cellArray(Point<int> p, Point<int> q, Point<int> r, const ColorGrid &grid)
{
    writePackedCellArray(encodeCellOrigins(p, q, r), grid, false);
}

void BinaryMetafileWriter::cellArrayReal(const RealVdcPoint &p, const RealVdcPoint &q,
    const RealVdcPoint &r, const ColorGrid &grid)
{
    writePackedCellArray(encodeCellOrigins(p, q, r), grid, false);
}

void BinaryMetafileWriter::cellArray(Point<int> p, Point<int> q, Point<int> r,
    int colorPrecision, int nx, int ny, const int *colors)
{
    const std::optional<std::size_t> count = gridCellCount(nx, ny);
    if (!count || colors == nullptr || colorPrecision < 0)
        throw std::invalid_argument("Invalid cell array dimensions or data");
    ColorGrid grid{nx, ny, static_cast<std::uint32_t>(colorPrecision), {}};
    grid.cells.reserve(*count);
    for (std::size_t i = 0; i < *count; ++i)
        grid.cells.emplace_back(ColorIndex{checkedColorValue(colors[i])});

    // Part 3 also permits the last row to use the full word-aligned length.
    writePackedCellArray(encodeCellOrigins(p, q, r), grid, true);
}

void BinaryMetafileWriter::lineType(int value)
{
    startElement(5, (int) LType);

    writeSignedIndex(value);

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::writeStrokeIndexes(int id, int first, std::optional<int> second)
{
    if (first <= 0 || (second && *second <= 0))
        throw std::invalid_argument("Stroke indexes must be positive");
    startElement(5, id);
    writeSignedIndex(first);
    if (second)
        writeSignedIndex(*second);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::writeStrokeReal(int elementClass, int id, const RealOperand &value)
{
    if (!validStrokeReal(id, value))
        throw std::invalid_argument("Stroke real operand is out of range");
    const double *number = std::get_if<double>(&value);
    const std::uint64_t operand = number ? encodeReal(*number) : encodeFixedPoint(std::get<FixedPointReal>(value));
    startElement(elementClass, id);
    writeUnsignedInt(operand, m_realWidth);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::lineCap(int cap, int dashCap)
{
    writeStrokeIndexes(LCap, cap, dashCap);
}

void BinaryMetafileWriter::lineJoin(int join)
{
    writeStrokeIndexes(LJoin, join);
}

void BinaryMetafileWriter::lineTypeContinuation(int mode)
{
    writeStrokeIndexes(LTypeCont, mode);
}

void BinaryMetafileWriter::edgeCap(int cap, int dashCap)
{
    writeStrokeIndexes(ECap, cap, dashCap);
}

void BinaryMetafileWriter::edgeJoin(int join)
{
    writeStrokeIndexes(EJoin, join);
}

void BinaryMetafileWriter::edgeTypeContinuation(int mode)
{
    writeStrokeIndexes(ETypeCont, mode);
}

void BinaryMetafileWriter::lineTypeInitialOffset(const RealOperand &value)
{
    writeStrokeReal(5, LTypeOffset, value);
}

void BinaryMetafileWriter::edgeTypeInitialOffset(const RealOperand &value)
{
    writeStrokeReal(5, ETypeOffset, value);
}

void BinaryMetafileWriter::mitreLimit(const RealOperand &value)
{
    writeStrokeReal(3, MitreLimitId, value);
}

void BinaryMetafileWriter::lineWidth(float value)
{
    lineWidth(FloatingPointReal{value});
}

void BinaryMetafileWriter::lineWidth(FloatingPointReal value)
{
    writeSizeAttribute(LWidth, m_modes.lineWidth, value.value);
}

void BinaryMetafileWriter::lineWidth(FixedPointReal value)
{
    writeSizeAttribute(LWidth, m_modes.lineWidth, value);
}

void BinaryMetafileWriter::edgeWidth(float value)
{
    writeSizeAttribute(EdWidth, m_modes.edgeWidth, static_cast<double>(value));
}

void BinaryMetafileWriter::edgeWidth(FixedPointReal value)
{
    writeSizeAttribute(EdWidth, m_modes.edgeWidth, value);
}

void BinaryMetafileWriter::edgeWidth(FloatingPointReal value)
{
    writeSizeAttribute(EdWidth, m_modes.edgeWidth, value.value);
}

void BinaryMetafileWriter::writeColorOperand(const ColorValue &color)
{
    if (const ColorIndex *index = std::get_if<ColorIndex>(&color))
        writeColorIndex(index->value);
    else
        writeDirectColor(std::get<DirectColor>(color));
}

void BinaryMetafileWriter::writeColorAttribute(int elementCode, const ColorValue &color)
{
    validateColorOperand(color, std::holds_alternative<ColorIndex>(color) ? colorIndexLimit() : colorComponentLimit());
    startElement(5, elementCode);
    writeColorOperand(color);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::hatchStyleDefinition(int index, HatchStyle style, const std::array<BundleSize, 4> &directions,
    const BundleSize &dutyCycle, const std::vector<int> &gaps, const std::vector<int> &lineTypes)
{
    validateHatchDefinition(index, style, gaps, lineTypes);
    const std::int64_t integerLimit = signedIntegerLimit(m_intPrecision);
    const std::int64_t indexLimit = signedIntegerLimit(m_indexPrecision);
    if (index < -indexLimit || gaps.size() >= static_cast<std::uint64_t>(integerLimit)
        || std::any_of(gaps.begin(), gaps.end(), [integerLimit](int number) { return number >= integerLimit; })
        || std::any_of(lineTypes.begin(), lineTypes.end(), [indexLimit](int number) { return number < -indexLimit || number >= indexLimit; }))
        throw std::out_of_range("Hatch definition exceeds binary precision");
    std::vector<EncodedSize> encoded;
    for (const BundleSize &value : directions)
        encoded.push_back(std::visit([this](auto operand) { return encodeSize(m_modes.interior, operand, true); }, value));
    const EncodedSize cycle = std::visit([this](auto operand) { return encodeSize(m_modes.interior, operand); }, dutyCycle);

    startElement(2, HatchStyleDef);
    writeSignedIndex(index);
    writeEnumeration(static_cast<int>(style));
    for (const EncodedSize &value : encoded)
        writeUnsignedInt(value.bits, value.width);
    writeUnsignedInt(cycle.bits, cycle.width);
    writeSignedInt(static_cast<int>(gaps.size()));
    for (int gap : gaps)
        writeSignedInt(gap);
    for (int type : lineTypes)
        writeSignedIndex(type);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::geometricPatternDefinition(int index, int segment, const VdcPoint &first, const VdcPoint &second)
{
    if (index <= 0 || !distinctVdcPoints(first, second))
        throw std::invalid_argument("A geometric pattern requires a positive index and distinct corners");
    if (!m_segments.contains(segment) || m_segments.active == segment)
        throw std::logic_error("Geometric pattern refers to an undefined segment");
    if (index >= signedIntegerLimit(m_indexPrecision))
        throw std::out_of_range("Geometric pattern index exceeds index precision");
    const Point<std::uint64_t> firstPoint = encodeVdcOperandPoint(first);
    const Point<std::uint64_t> secondPoint = encodeVdcOperandPoint(second);

    startElement(2, GeoPatternDef);
    writeSignedIndex(index);
    writeName(segment);
    const int precision = m_vdcType == VdcType::Integer ? m_vdcPrecision.integerWidth : m_vdcPrecision.realWidth;
    writeUnsignedInt(firstPoint.x, precision);
    writeUnsignedInt(firstPoint.y, precision);
    writeUnsignedInt(secondPoint.x, precision);
    writeUnsignedInt(secondPoint.y, precision);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::lineAndEdgeTypeDefinition(int type, const BundleSize &repeatLength,
    const std::vector<int> &dashes)
{
    if (type >= 0 || dashes.empty())
        throw std::invalid_argument("A line type definition requires a negative index and at least one dash");
    if (type < -signedIntegerLimit(m_indexPrecision))
        throw std::out_of_range("Line type index exceeds index precision");
    const std::int64_t dashLimit = signedIntegerLimit(m_intPrecision);
    for (int dash : dashes)
        if (dash < 0 || dash >= dashLimit)
            throw std::out_of_range("Dash length exceeds integer precision");
    const EncodedSize size = std::visit([this](auto value) { return encodeSize(m_modes.lineWidth, value); }, repeatLength);

    startElement(2, LineEdgeTypeDef);
    writeSignedIndex(type);
    writeUnsignedInt(size.bits, size.width);
    for (int dash : dashes)
        writeSignedInt(dash);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::writeBundleRepresentation(int elementCode, SpecificationMode mode, int bundleIndex,
    int type, const BundleSize &size, const ColorValue &color)
{
    if (bundleIndex <= 0 || type == 0)
        throw std::invalid_argument("A bundle index must be positive and its type must be nonzero");
    validateColorOperand(color, std::holds_alternative<ColorIndex>(color) ? colorIndexLimit() : colorComponentLimit());
    const std::int64_t indexLimit = signedIntegerLimit(m_indexPrecision);
    if (bundleIndex >= indexLimit || type < -indexLimit || type >= indexLimit)
        throw std::out_of_range("Bundle index or type exceeds index precision");
    const EncodedSize encoded = std::visit([this, mode](auto value) { return encodeSize(mode, value); }, size);
    startElement(2, elementCode);
    writeSignedIndex(bundleIndex);
    writeSignedIndex(type);
    writeUnsignedInt(encoded.bits, encoded.width);
    writeColorOperand(color);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::lineColor(int value)
{
    lineColor(ColorIndex{checkedColorValue(value)});
}

void BinaryMetafileWriter::lineColor(ColorValue color)
{
    writeColorAttribute(LColour, color);
}

void BinaryMetafileWriter::markerType(int value)
{
    startElement(5, (int) MType);

    writeSignedIndex(value);

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::markerSize(float value)
{
    markerSize(FloatingPointReal{value});
}

void BinaryMetafileWriter::markerSize(FloatingPointReal value)
{
    writeSizeAttribute(MSize, m_modes.markerSize, value.value);
}

void BinaryMetafileWriter::markerSize(FixedPointReal value)
{
    writeSizeAttribute(MSize, m_modes.markerSize, value);
}

void BinaryMetafileWriter::markerColor(int value)
{
    markerColor(ColorIndex{checkedColorValue(value)});
}

void BinaryMetafileWriter::markerColor(ColorValue color)
{
    writeColorAttribute(MColour, color);
}

void BinaryMetafileWriter::textFontIndex(int value)
{
    startElement(5, (int) TFIndex);

    writeSignedIndex(value);

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::textPrecision(TextPrecision value)
{
    startElement(5, (int) TPrec);

    writeEnumeration(static_cast<int>(value));

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::charExpansion(float value)
{
    charExpansion(FloatingPointReal{value});
}

void BinaryMetafileWriter::charExpansion(FloatingPointReal value)
{
    writeRealAttribute(CExpFac, encodeReal(value.value));
}

void BinaryMetafileWriter::charExpansion(FixedPointReal value)
{
    writeRealAttribute(CExpFac, encodeFixedPoint(value));
}

void BinaryMetafileWriter::charSpacing(float value)
{
    charSpacing(FloatingPointReal{value});
}

void BinaryMetafileWriter::charSpacing(FloatingPointReal value)
{
    writeRealAttribute(CSpace, encodeReal(value.value));
}

void BinaryMetafileWriter::charSpacing(FixedPointReal value)
{
    writeRealAttribute(CSpace, encodeFixedPoint(value));
}

void BinaryMetafileWriter::textColor(int index)
{
    textColor(ColorIndex{checkedColorValue(index)});
}

void BinaryMetafileWriter::textColor(ColorValue color)
{
    writeColorAttribute(TColour, color);
}

void BinaryMetafileWriter::charHeight(int value)
{
    requireVdcType(VdcType::Integer);
    writeSizeAttribute(CHeight, SpecificationMode::Absolute, static_cast<double>(value));
}

void BinaryMetafileWriter::charHeightReal(const RealVdcCoordinate &value)
{
    requireVdcType(VdcType::Real);
    std::visit([this](auto height) { writeSizeAttribute(CHeight, SpecificationMode::Absolute, height); }, value);
}

void BinaryMetafileWriter::charOrientation(int upX, int upY, int baseX, int baseY)
{
    const Point<int> vectors[]{{upX, upY}, {baseX, baseY}};
    writeIntegerPoints(5, COrient, vectors, 2);
}

void BinaryMetafileWriter::charOrientationReal(const RealVdcPoint &up, const RealVdcPoint &base)
{
    const RealVdcPoint vectors[]{up, base};
    writeRealPoints(5, COrient, vectors, 2);
}

void BinaryMetafileWriter::textPath(TextPath value)
{
    startElement(5, (int) TPath);

    writeEnumeration(static_cast<int>(value));

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::textAlignment(HorizAlign horiz, VertAlign vert, float contHoriz, float contVert)
{
    textAlignment(horiz, vert, FloatingPointReal{contHoriz}, FloatingPointReal{contVert});
}

void BinaryMetafileWriter::textAlignment(
    HorizAlign horiz, VertAlign vert, FloatingPointReal contHoriz, FloatingPointReal contVert)
{
    writeRealTextAlignment(horiz, vert, encodeReal(contHoriz.value), encodeReal(contVert.value));
}

void BinaryMetafileWriter::textAlignment(
    HorizAlign horiz, VertAlign vert, FixedPointReal contHoriz, FixedPointReal contVert)
{
    writeRealTextAlignment(horiz, vert, encodeFixedPoint(contHoriz), encodeFixedPoint(contVert));
}

void BinaryMetafileWriter::writeRealTextAlignment(
    HorizAlign horiz, VertAlign vert, std::uint64_t horizontal, std::uint64_t vertical)
{
    startElement(5, (int) TAlign);

    writeEnumeration(static_cast<int>(horiz));
    writeEnumeration(static_cast<int>(vert));
    writeUnsignedInt(horizontal, m_realWidth);
    writeUnsignedInt(vertical, m_realWidth);

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::aspectSourceFlags(const std::vector<AspectSourceFlag> &flags)
{
    validateAspectSourceFlags(flags);
    startElement(5, AspsFlags);
    for (const AspectSourceFlag &flag : flags)
    {
        writeEnumeration(static_cast<int>(flag.aspect));
        writeEnumeration(static_cast<int>(flag.source));
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::interiorStyleSpecificationMode(SpecificationMode mode)
{
    writeSizeMode(InteriorModeId, mode);
    m_modes.interior = mode;
}

void BinaryMetafileWriter::interpolatedInterior(InterpolationStyle style, const std::vector<BundleSize> &geometry,
    const std::vector<RealOperand> &stages, const std::vector<ColorValue> &colors)
{
    const std::size_t geometrySize = interpolationGeometrySize(style);
    if (geometrySize == 0 || geometry.size() != geometrySize || !validInterpolationGeometry(geometry)
        || !validInterpolationStages(style, stages) || colors.size() != interpolationColorCount(style, stages.size()))
        throw std::invalid_argument("Invalid interpolated interior operands");
    for (const ColorValue &color : colors)
        validateColorOperand(color, m_modes.color == ColorMode::Indexed ? colorIndexLimit() : colorComponentLimit());

    if (stages.size() >= static_cast<std::uint64_t>(signedIntegerLimit(m_intPrecision)))
        throw std::out_of_range("Interpolation stage count exceeds integer precision");
    std::vector<EncodedSize> encodedGeometry;
    for (const BundleSize &item : geometry)
        encodedGeometry.push_back(std::visit([this](auto value) { return encodeSize(m_modes.interior, value, true); }, item));
    std::vector<std::uint64_t> encodedStages;
    for (const RealOperand &stage : stages)
    {
        const double *number = std::get_if<double>(&stage);
        encodedStages.push_back(number ? encodeReal(*number) : encodeFixedPoint(std::get<FixedPointReal>(stage)));
    }
    startElement(5, InterpInterior);
    writeSignedIndex(static_cast<int>(style));
    for (const EncodedSize &value : encodedGeometry)
        writeUnsignedInt(value.bits, value.width);
    writeSignedInt(static_cast<int>(stages.size()));
    for (std::uint64_t value : encodedStages)
        writeUnsignedInt(value, m_realWidth);
    for (const ColorValue &color : colors)
        writeColorOperand(color);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::textScoreType(const std::vector<TextScoreFlag> &scores)
{
    if (scores.empty())
        throw std::invalid_argument("At least one text score is required");
    for (const TextScoreFlag &score : scores)
        if (score.type <= 0 || score.type >= signedIntegerLimit(m_indexPrecision))
            throw std::out_of_range("Text score index is out of range");

    startElement(5, TextScore);
    for (const TextScoreFlag &score : scores)
    {
        writeSignedIndex(score.type);
        writeEnumeration(score.enabled ? 1 : 0);
    }
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::restrictedTextType(int type)
{
    if (type <= 0 || type >= signedIntegerLimit(m_indexPrecision))
        throw std::out_of_range("Restricted text type is out of range");
    startElement(5, RestrictedTextTypeId);
    writeSignedIndex(type);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::interiorStyle(InteriorStyle value)
{
    interiorStyleName(value, m_metafileVersion);
    startElement(5, (int) IntStyle);

    writeEnumeration(static_cast<int>(value));

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::fillColor(int value)
{
    fillColor(ColorIndex{checkedColorValue(value)});
}

void BinaryMetafileWriter::fillColor(ColorValue color)
{
    writeColorAttribute(FillColour, color);
}

void BinaryMetafileWriter::hatchIndex(int value)
{
    startElement(5, (int) HatchIndex);

    writeSignedIndex(value);

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::patternIndex(int value)
{
    startElement(5, (int) PatIndex);

    writeSignedIndex(value);

    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::writeIndexAttribute(int elementCode, int value)
{
    const std::int64_t limit = signedIntegerLimit(m_indexPrecision);
    if (value < -limit || value >= limit)
        throw std::out_of_range("Attribute index exceeds the active index precision");
    startElement(5, elementCode);
    writeSignedIndex(value);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::writeBundleIndex(int elementCode, int index)
{
    if (index <= 0)
        throw std::invalid_argument("A bundle index must be positive");
    writeIndexAttribute(elementCode, index);
}

void BinaryMetafileWriter::lineBundleIndex(int index)
{
    writeBundleIndex(LBIndex, index);
}

void BinaryMetafileWriter::markerBundleIndex(int index)
{
    writeBundleIndex(MBIndex, index);
}

void BinaryMetafileWriter::textBundleIndex(int index)
{
    writeBundleIndex(TBIndex, index);
}

void BinaryMetafileWriter::fillBundleIndex(int index)
{
    writeBundleIndex(FillBIndex, index);
}

void BinaryMetafileWriter::edgeBundleIndex(int index)
{
    writeBundleIndex(EdBIndex, index);
}

void BinaryMetafileWriter::edgeType(int value)
{
    if (value == 0)
        throw std::invalid_argument("An edge type must be nonzero");
    writeIndexAttribute(EType, value);
}

void BinaryMetafileWriter::edgeColor(ColorValue color)
{
    writeColorAttribute(EdColour, color);
}

void BinaryMetafileWriter::edgeVisibility(bool enabled)
{
    startElement(5, EdVis);
    writeEnumeration(enabled ? 1 : 0);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::fillReferencePoint(Point<int> point)
{
    writeIntegerPoints(5, FillRef, &point, 1);
}

void BinaryMetafileWriter::fillReferencePointReal(const RealVdcPoint &point)
{
    writeRealPoints(5, FillRef, &point, 1);
}

void BinaryMetafileWriter::patternSize(Point<int> height, Point<int> width)
{
    if (m_modes.interior != SpecificationMode::Absolute)
    {
        patternSizeReal({static_cast<double>(height.x), static_cast<double>(height.y)},
            {static_cast<double>(width.x), static_cast<double>(width.y)});
        return;
    }
    const Point<int> vectors[] = {height, width};
    writeIntegerPoints(5, PatSize, vectors, std::size(vectors));
}

void BinaryMetafileWriter::patternSizeReal(const RealVdcPoint &height, const RealVdcPoint &width)
{
    if (m_modes.interior != SpecificationMode::Absolute)
    {
        const auto encode = [this](const RealVdcCoordinate &coordinate) {
            return std::visit([this](auto value) { return encodeSize(m_modes.interior, value, true); }, coordinate);
        };
        const std::array<EncodedSize, 4> values{encode(height.x), encode(height.y), encode(width.x), encode(width.y)};
        startElement(5, PatSize);
        for (const EncodedSize &value : values)
            writeUnsignedInt(value.bits, value.width);
        flushElement(Flush::Final);
        flushBuffer();
        return;
    }
    const RealVdcPoint vectors[] = {height, width};
    writeRealPoints(5, PatSize, vectors, std::size(vectors));
}

void BinaryMetafileWriter::patternTable(int index, const ColorGrid &grid)
{
    if (index <= 0)
        throw std::invalid_argument("A pattern table index must be positive");
    if (index >= signedIntegerLimit(m_indexPrecision))
        throw std::out_of_range("Pattern table index exceeds the active index precision");
    const int width = validatePackedRaster(grid);
    validateRasterInteger(grid.columns);
    validateRasterInteger(grid.rows);

    startElement(5, PatTab);
    writeSignedIndex(index);
    writeRasterDimensions(grid.columns, grid.rows, grid.localPrecision);
    RasterBitWriter bits([this](unsigned int octet) { writeByte(octet); });
    for (const ColorValue &color : grid.cells)
        bits.writeColor(color, width);
    bits.finishRow(false);
    flushElement(Flush::Final);
    flushBuffer();
}

void BinaryMetafileWriter::colorTable(int startIndex, const std::vector<Color> &colors)
{
    colorTable(ColorIndex{checkedColorValue(startIndex)}, mapNormalizedColors(colors, colorComponentLimit()));
}

void BinaryMetafileWriter::colorTable(ColorIndex startIndex, const std::vector<DirectColor> &colors)
{
    validateColorTable(startIndex, colors.size(), colorIndexLimit());
    for (DirectColor color : colors)
        validateDirectColor(color, colorComponentLimit());

    startElement(5, ColTab);
    writeColorIndex(startIndex.value);
    for (DirectColor color : colors)
        writeDirectColor(color);
    flushElement(Flush::Final);
    flushBuffer();
}

}        // namespace cgm
