#include <charconv>
#include <cmath>
#include <iostream>
#include <limits>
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

#include "clear_text.h"
#include "gkscore.h"
#include "impl.h"
#include "raster.h"

static const char quoteChar = '"'; /* std. quote character: ' or " */
static const int maxStrLen = 128;  /* max length of std. strings */

namespace cgm
{

ClearTextMetafileWriter::ClearTextMetafileWriter(std::ostream &stream, std::optional<std::uint8_t> iso2022Final)
    : MetafileStreamWriter(stream), m_iso2022Final(iso2022Final)
{
}

ClearTextMetafileWriter::ClearTextMetafileWriter(int fd)
    : MetafileStreamWriter(fd)
{
}

void ClearTextMetafileWriter::finishLine()
{
    if (m_outputIndex != 0)
    {
        appendBufferByte('\n');
        flushBuffer();
    }
}

void ClearTextMetafileWriter::appendBufferByte(char value)
{
    if (m_outputIndex == max_buffer)
    {
        flushBuffer();
    }

    m_output[m_outputIndex++] = value;
}

void ClearTextMetafileWriter::writeString(std::string_view text)
{
    if (m_outputIndex != 0 && m_outputIndex + text.size() >= cgmt_recl)
    {
        finishLine();
        for (int column = 0; column < 3; ++column)
        {
            appendBufferByte(' ');
        }
    }

    for (char value : text)
        appendBufferByte(value);
}

void ClearTextMetafileWriter::startElement(int elemClass, int elemCode)
{
    prepareElement(elemClass, elemCode);
    writeString(cgmt_cptr[elemClass][elemCode]);
}

void ClearTextMetafileWriter::flushElement()
{
    const char terminator = ';'; /* std. terminator character: ; or / */
    appendBufferByte(terminator);
    finishLine();
    recordElement();
}

void ClearTextMetafileWriter::writeQuotedString(std::string_view value)
{
    appendBufferByte(' ');
    appendBufferByte(quoteChar);
    for (const char byte : value)
    {
        if (byte == quoteChar)
            appendBufferByte(quoteChar);
        appendBufferByte(byte);
    }
    appendBufferByte(quoteChar);
}

void ClearTextMetafileWriter::writeSignedInt(int value)
{
    char token[std::numeric_limits<int>::digits10 + 4];
    snprintf(token, sizeof(token), " %d", value);
    writeString(token);
}

template<typename Real>
static std::string formatReal(Real value)
{
    if (!std::isfinite(value))
    {
        throw std::invalid_argument("Clear-text real operands must be finite");
    }

    char token[32];
    token[0] = ' ';
    const std::to_chars_result result = std::to_chars(token + 1, token + sizeof(token), value);
    if (result.ec != std::errc{})
    {
        throw std::range_error("Unable to format clear-text real operand");
    }

    return std::string(token, result.ptr);
}

void ClearTextMetafileWriter::writeRealAttribute(int elementCode, float value)
{
    const std::string operand = formatReal(value);

    startElement(5, elementCode);
    writeString(operand.c_str());
    flushElement();
}

void ClearTextMetafileWriter::writeSizeAttribute(int elementCode, SpecificationMode mode, float value)
{
    if (value < 0)
        throw std::out_of_range("Size must be nonnegative");
    if (mode != SpecificationMode::Absolute || m_vdcType == VdcType::Real)
    {
        writeRealAttribute(elementCode, value);
        return;
    }

    const int coordinate = integerVdcSize(value);
    startElement(5, elementCode);
    writeSignedInt(coordinate);
    flushElement();
}

static std::string formatIntegerPoint(Point<int> point)
{
    return " " + std::to_string(point.x) + "," + std::to_string(point.y);
}

void ClearTextMetafileWriter::writeIntPoint(int x, int y)
{
    const std::string point = formatIntegerPoint({x, y});
    writeString(point.c_str());
}

static std::string formatFixedPoint(FixedPointReal value)
{
    constexpr std::uint64_t unit = std::uint64_t{1} << 32;
    const std::int64_t scaled = value.whole * static_cast<std::int64_t>(unit) + value.fraction;
    const std::uint64_t bits = static_cast<std::uint64_t>(scaled);
    const std::uint64_t magnitude = scaled < 0 ? std::uint64_t{0} - bits : bits;
    std::string token = (scaled < 0 ? "-" : "") + std::to_string(magnitude / unit);
    std::uint64_t remainder = magnitude % unit;
    if (remainder != 0)
    {
        token.push_back('.');
        while (remainder != 0)
        {
            remainder *= 10;
            token.push_back(static_cast<char>('0' + remainder / unit));
            remainder %= unit;
        }
    }
    return token;
}

std::string ClearTextMetafileWriter::formatVdcCoordinate(const RealVdcCoordinate &coordinate) const
{
    const double *decimal = std::get_if<double>(&coordinate);
    if (decimal)
    {
        if (!(*decimal >= m_vdcRealRange.minimum && *decimal <= m_vdcRealRange.maximum))
            throw std::out_of_range("Real VDC coordinate is outside the declared range");
        return formatReal(*decimal).substr(1);
    }

    const FixedPointReal fixed = std::get<FixedPointReal>(coordinate);
    const double value = fixed.whole + std::ldexp(static_cast<double>(fixed.fraction), -32);
    if (value < m_vdcRealRange.minimum || value > m_vdcRealRange.maximum)
        throw std::out_of_range("Real VDC coordinate is outside the declared range");
    return formatFixedPoint(fixed);
}

void ClearTextMetafileWriter::resetVdcRealRange()
{
    m_vdcRealRange = m_defaultVdcRealRange;
}

void ClearTextMetafileWriter::writeIso2022Escape(std::uint8_t finalByte)
{
    appendBufferByte(static_cast<char>(iso2022Escape));
    appendBufferByte('%');
    appendBufferByte(static_cast<char>(finalByte));
    flushBuffer();
}

void ClearTextMetafileWriter::beginMetafile(std::string_view identifier)
{
    prepareElement(0, B_Mf);
    if (m_iso2022Final)
        writeIso2022Escape(*m_iso2022Final);
    writeString(cgmt_delim[B_Mf]);
    m_colorComponentLimit = 255;
    m_colorIndexLimit = 127;
    m_nameMinimum = -32767;
    m_nameMaximum = 32767;
    resetMetafileDefaults();
    m_defaultVdcRealRange = {};
    resetVdcRealRange();

    writeQuotedString(identifier);

    flushElement();
}

void ClearTextMetafileWriter::endMetafile()
{
    startElement(0, E_Mf);
    flushElement();
    if (m_iso2022Final)
        writeIso2022Escape(iso2022Return);
}

void ClearTextMetafileWriter::beginPicture(std::string_view identifier)
{
    startElement(0, (int) B_Pic);
    resetPictureModes();
    resetVdcRealRange();

    writeQuotedString(identifier);

    flushElement();
}

void ClearTextMetafileWriter::writeName(int name)
{
    if (name < m_nameMinimum || name > m_nameMaximum)
        throw std::out_of_range("Name exceeds the declared range");
    writeSignedInt(name);
}

std::string ClearTextMetafileWriter::formatVdcOperandPoint(const VdcPoint &point) const
{
    if (const Point<std::int64_t> *integer = std::get_if<Point<std::int64_t>>(&point))
    {
        requireVdcType(VdcType::Integer);
        return " " + std::to_string(integer->x) + " " + std::to_string(integer->y);
    }
    requireVdcType(VdcType::Real);
    const RealVdcPoint &real = std::get<RealVdcPoint>(point);
    return " " + formatVdcCoordinate(real.x) + " " + formatVdcCoordinate(real.y);
}

void ClearTextMetafileWriter::writeSegmentMatrix(int elementCode, int name, const SegmentTransform &transform,
    std::optional<bool> applySegmentTransform)
{
    std::array<std::string, 4> linear;
    for (std::size_t i = 0; i < linear.size(); ++i)
    {
        const RealOperand &value = transform.linear[i];
        if (const double *number = std::get_if<double>(&value))
            linear[i] = formatReal(*number);
        else
            linear[i] = " " + formatFixedPoint(std::get<FixedPointReal>(value));
    }
    const std::string translation = formatVdcOperandPoint(transform.translation);
    startElement(8, elementCode);
    writeName(name);
    for (const std::string &value : linear)
        writeString(value.c_str());
    writeString(translation.c_str());
    if (applySegmentTransform)
        writeString(*applySegmentTransform ? " Yes" : " No");
    flushElement();
}

void ClearTextMetafileWriter::segmentTransformation(int name, const SegmentTransform &transform)
{
    validateSegmentAttribute(SegTran, name);
    writeSegmentMatrix(SegTran, name, transform, std::nullopt);
}

void ClearTextMetafileWriter::segmentHighlighting(int name, bool highlighted)
{
    validateSegmentAttribute(SegHigl, name);
    startElement(8, SegHigl);
    writeName(name);
    writeString(highlighted ? " Highl" : " Normal");
    flushElement();
}

void ClearTextMetafileWriter::segmentDisplayPriority(int name, int priority)
{
    validateSegmentAttribute(SegDispPri, name);
    if (priority < 0)
        throw std::invalid_argument("Segment priority must be nonnegative");
    startElement(8, SegDispPri);
    writeName(name);
    writeSignedInt(priority);
    flushElement();
}

void ClearTextMetafileWriter::segmentPickPriority(int name, int priority)
{
    validateSegmentAttribute(SegPickPri, name);
    if (priority < 0)
        throw std::invalid_argument("Segment priority must be nonnegative");
    startElement(8, SegPickPri);
    writeName(name);
    writeSignedInt(priority);
    flushElement();
}

void ClearTextMetafileWriter::copySegment(int name, const SegmentTransform &transform, bool applySegmentTransform)
{
    validateCopiedSegment(name);
    writeSegmentMatrix(CopySeg, name, transform, applySegmentTransform);
}

void ClearTextMetafileWriter::inheritanceFilter(const std::vector<InheritanceSelector> &selectors, InheritanceSource source)
{
    validateInheritanceFilter(selectors, source);
    startElement(8, InhFilter);
    for (InheritanceSelector selector : selectors)
    {
        appendBufferByte(' ');
        writeString(inheritanceSelectorName(selector));
    }
    writeString(source == InheritanceSource::StateList ? " StList" : " Seg");
    flushElement();
}

void ClearTextMetafileWriter::clipInheritance(ClipInheritance value)
{
    validateClipInheritance(value);
    startElement(8, ClipInh);
    writeString(value == ClipInheritance::StateList ? " StList" : " Intersection");
    flushElement();
}

void ClearTextMetafileWriter::beginSegment(int name)
{
    validateSegmentName(name);
    startElement(0, B_Seg);
    writeName(name);
    flushElement();
    recordSegmentDefinition(name);
}

void ClearTextMetafileWriter::endSegment()
{
    startElement(0, E_Seg);
    if (m_pictureState == PictureState::Outside)
        m_defaultVdcRealRange = m_vdcRealRange;
    flushElement();
}

void ClearTextMetafileWriter::namePrecisionBinary(int width)
{
    throw std::logic_error("Binary name precision requires a binary writer");
}

void ClearTextMetafileWriter::namePrecisionClearText(int minimum, int maximum)
{
    if (minimum > maximum)
        throw std::invalid_argument("Invalid clear-text name range");
    startElement(1, NamePrec);
    writeSignedInt(minimum);
    writeSignedInt(maximum);
    flushElement();
    m_nameMinimum = minimum;
    m_nameMaximum = maximum;
}

void ClearTextMetafileWriter::segmentPriorityExtent(int minimum, int maximum)
{
    if (minimum < 0 || maximum < minimum)
        throw std::invalid_argument("Invalid segment priority extent");
    startElement(1, SegPriExt);
    writeSignedInt(minimum);
    writeSignedInt(maximum);
    flushElement();
}

void ClearTextMetafileWriter::writeClippingMode(int elementCode, ClippingMode mode)
{
    const int ordinal = static_cast<int>(mode);
    constexpr const char *names[] = {" Locus", " Shape", " LocusThenShape"};
    if (ordinal < 0 || ordinal > 2)
        throw std::invalid_argument("Invalid clipping mode");
    startElement(3, elementCode);
    writeString(names[ordinal]);
    flushElement();
}

void ClearTextMetafileWriter::lineClippingMode(ClippingMode mode)
{
    writeClippingMode(LineClipMode, mode);
}

void ClearTextMetafileWriter::markerClippingMode(ClippingMode mode)
{
    writeClippingMode(MarkerClipMode, mode);
}

void ClearTextMetafileWriter::edgeClippingMode(ClippingMode mode)
{
    writeClippingMode(EdgeClipMode, mode);
}

void ClearTextMetafileWriter::auxiliaryColor(const ColorValue &color)
{
    validateColorOperand(color, m_modes.color == ColorMode::Indexed ? m_colorIndexLimit : m_colorComponentLimit);
    startElement(3, AuxCol);
    writeColorOperand(color);
    flushElement();
}

void ClearTextMetafileWriter::transparency(bool enabled)
{
    startElement(3, Transp);
    writeString(enabled ? " On" : " Off");
    flushElement();
}

void ClearTextMetafileWriter::transparentCellColor(bool enabled, const ColorValue &color)
{
    validateColorOperand(color, m_modes.color == ColorMode::Indexed ? m_colorIndexLimit : m_colorComponentLimit);
    startElement(3, TranspCellColor);
    writeString(enabled ? " On" : " Off");
    writeColorOperand(color);
    flushElement();
}

void ClearTextMetafileWriter::beginProtectionRegion(int index)
{
    if (index <= 0)
        throw std::invalid_argument("Protection region index must be positive");
    startElement(0, B_ProtRegion);
    writeSignedInt(index);
    flushElement();
}

void ClearTextMetafileWriter::endProtectionRegion()
{
    startElement(0, E_ProtRegion);
    flushElement();
}

void ClearTextMetafileWriter::protectionRegionIndicator(int index, ProtectionRegionMode mode)
{
    const int ordinal = static_cast<int>(mode);
    if (index <= 0 || ordinal < 1 || ordinal > 3)
        throw std::invalid_argument("Invalid protection region indicator");
    startElement(3, ProtRegion);
    writeSignedInt(index);
    writeSignedInt(ordinal);
    flushElement();
}

void ClearTextMetafileWriter::beginCompoundLine()
{
    startElement(0, B_CompoundLine);
    flushElement();
}

void ClearTextMetafileWriter::endCompoundLine()
{
    startElement(0, E_CompoundLine);
    flushElement();
}

void ClearTextMetafileWriter::beginCompoundTextPath()
{
    startElement(0, B_CompoundTextPath);
    flushElement();
}

void ClearTextMetafileWriter::endCompoundTextPath()
{
    startElement(0, E_CompoundTextPath);
    flushElement();
}

void ClearTextMetafileWriter::generalizedTextPathMode(GeneralizedTextPathMode mode)
{
    const int ordinal = static_cast<int>(mode);
    constexpr const char *names[] = {" Off", " NonAxis", " Axis"};
    if (ordinal < 0 || ordinal > 2)
        throw std::invalid_argument("Invalid generalized text path mode");
    startElement(3, GenTextMode);
    writeString(names[ordinal]);
    flushElement();
}

void ClearTextMetafileWriter::savePrimitiveContext(int name)
{
    startElement(3, SavePrimCtx);
    writeName(name);
    flushElement();
    contextNames().insert(name);
}

void ClearTextMetafileWriter::restorePrimitiveContext(int name)
{
    if (contextNames().count(name) == 0)
        throw std::logic_error("Primitive context was not saved in this scope");
    startElement(3, RestorePrimCtx);
    writeName(name);
    flushElement();
}

void ClearTextMetafileWriter::pickIdentifier(int name)
{
    startElement(5, PickId);
    writeName(name);
    flushElement();
}

void ClearTextMetafileWriter::beginFigure()
{
    startElement(0, B_Figure);
    flushElement();
}

void ClearTextMetafileWriter::endFigure()
{
    startElement(0, E_Figure);
    flushElement();
}

void ClearTextMetafileWriter::newRegion()
{
    startElement(3, NewRegion);
    flushElement();
}

void ClearTextMetafileWriter::connectingEdge()
{
    startElement(4, ConnectingEdge);
    flushElement();
}

void ClearTextMetafileWriter::beginPictureBody()
{
    startElement(0, B_Pic_Body);
    flushElement();
    m_applicationVdc.startPicture(m_vdcRealRange);
}

void ClearTextMetafileWriter::endPicture()
{
    startElement(0, (int) E_Pic);

    flushElement();
}

void ClearTextMetafileWriter::metafileVersion(int value)
{
    validateMetafileVersion(value);
    startElement(1, MfVersion);

    writeSignedInt(value);

    flushElement();
    m_metafileVersion = value;
}

void ClearTextMetafileWriter::metafileDescription(std::string_view value)
{
    startElement(1, MfDescrip);

    writeQuotedString(value);

    flushElement();
}

void ClearTextMetafileWriter::vdcType(VdcType type)
{
    startElement(1, (int) cgm_class_1::vdcType);

    if (type == VdcType::Integer)
    {
        writeString(" Integer");
    }
    else if (type == VdcType::Real)
    {
        writeString(" Real");
    }

    flushElement();
    m_vdcType = type;
}

void ClearTextMetafileWriter::intPrecisionClearText(int min, int max)
{
    startElement(1, (int) IntPrec);

    writeSignedInt(min);
    writeSignedInt(max);

    flushElement();
}

void ClearTextMetafileWriter::intPrecisionBinary(int value)
{
    throw std::runtime_error("Unsupported method");
}

void ClearTextMetafileWriter::realPrecisionClearText(float minReal, float maxReal, int digits)
{
    const std::string minimum = formatReal(minReal);
    const std::string maximum = formatReal(maxReal);

    startElement(1, (int) RealPrec);

    writeString(minimum.c_str());
    writeString(maximum.c_str());
    writeSignedInt(digits);

    flushElement();
}

void ClearTextMetafileWriter::realPrecisionBinary(RealPrecision prec, int expWidth, int mantWidth)
{
    throw std::runtime_error("Unsupported method");
}

void ClearTextMetafileWriter::indexPrecisionClearText(int min, int max)
{
    startElement(1, (int) IndexPrec);

    writeSignedInt(min);
    writeSignedInt(max);

    flushElement();
}

void ClearTextMetafileWriter::indexPrecisionBinary(int value)
{
    throw std::runtime_error("Unsupported method");
}

void ClearTextMetafileWriter::colorPrecisionClearText(int max)
{
    colorPrecisionClearText(checkedColorValue(max));
}

void ClearTextMetafileWriter::colorPrecisionClearText(std::uint32_t max)
{
    if (max == 0)
        throw std::invalid_argument("Colour component limit must be positive");
    startElement(1, ColPrec);
    writeUnsignedColorValue(max);
    flushElement();
    m_colorComponentLimit = max;
}

void ClearTextMetafileWriter::colorPrecisionBinary(int value)
{
    throw std::runtime_error("Unsupported method");
}

void ClearTextMetafileWriter::colorIndexPrecisionClearText(int max)
{
    colorIndexPrecisionClearText(checkedColorValue(max));
}

void ClearTextMetafileWriter::colorIndexPrecisionClearText(std::uint32_t max)
{
    startElement(1, CIndPrec);
    writeUnsignedColorValue(max);
    flushElement();
    m_colorIndexLimit = max;
}

void ClearTextMetafileWriter::colorIndexPrecisionBinary(int value)
{
    throw std::runtime_error("Unsupported method");
}

void ClearTextMetafileWriter::maximumColorIndex(int max)
{
    maximumColorIndex(ColorIndex{checkedColorValue(max)});
}

void ClearTextMetafileWriter::maximumColorIndex(ColorIndex max)
{
    if (max.value > m_colorIndexLimit)
        throw std::out_of_range("Maximum colour index exceeds its precision");
    startElement(1, MaxCInd);
    writeUnsignedColorValue(max.value);
    flushElement();
    m_maximumColorIndex = max.value;
}

void ClearTextMetafileWriter::colorValueExtent(int redMin, int redMax, int greenMin, int greenMax, int blueMin, int blueMax)
{
    colorValueExtent({checkedColorValue(redMin), checkedColorValue(greenMin), checkedColorValue(blueMin)},
        {checkedColorValue(redMax), checkedColorValue(greenMax), checkedColorValue(blueMax)});
}

void ClearTextMetafileWriter::maximumVdcExtent(const VdcPoint &first, const VdcPoint &second)
{
    const std::string firstCorner = formatVdcOperandPoint(first);
    const std::string secondCorner = formatVdcOperandPoint(second);
    startElement(1, MaxVdcExt);
    writeString(firstCorner);
    writeString(secondCorner);
    flushElement();
}

void ClearTextMetafileWriter::applicationStructureDirectory(DirectoryLocationType type, const std::vector<ApplicationDirectoryEntry> &entries)
{
    const std::uint32_t limit = directoryLocationLimit(type);
    if (entries.empty())
        throw std::invalid_argument("Application structure directory requires at least one entry");
    for (const ApplicationDirectoryEntry &entry : entries)
        if (entry.location > limit)
            throw std::out_of_range("Application structure location exceeds the selected width");

    startElement(2, ApplicationDirectoryId);
    constexpr const char *names[]{" UI8", " UI16", " UI32"};
    writeString(names[static_cast<int>(type)]);
    for (const ApplicationDirectoryEntry &entry : entries)
    {
        writeQuotedString(entry.identifier);
        writeUnsignedColorValue(entry.location);
    }
    flushElement();
}

void ClearTextMetafileWriter::pictureDirectory(DirectoryLocationType type, const std::vector<PictureDirectoryEntry> &entries)
{
    validatePictureDirectory(type, entries);
    startElement(1, PictureDirectoryId);
    constexpr const char *names[]{" UI8", " UI16", " UI32"};
    writeString(names[static_cast<int>(type)]);
    for (const PictureDirectoryEntry &entry : entries)
    {
        writeQuotedString(entry.identifier);
        writeUnsignedColorValue(entry.pictureLocation);
        writeUnsignedColorValue(entry.applicationStructureDirectoryLocation);
    }
    flushElement();
}

void ClearTextMetafileWriter::colorCalibration(const ColorCalibration &calibration)
{
    if (!validColorCalibration(calibration, m_colorModel))
        throw std::invalid_argument("Calibration operands do not match the colour model");
    const std::size_t countLimit = static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (calibration.lookupTables[0].size() > countLimit || calibration.gridLocations.size() > countLimit)
        throw std::out_of_range("Calibration count exceeds integer precision");
    const std::uint32_t componentLimit = m_colorComponentLimit;
    for (const auto &table : calibration.lookupTables)
        for (const std::array<std::uint32_t, 2> &entry : table)
            if (entry[0] > componentLimit || entry[1] > componentLimit)
                throw std::out_of_range("Calibration component exceeds colour precision");
    for (const DirectColor &location : calibration.gridLocations)
        validateDirectColor(location, componentLimit);

    std::vector<std::string> prefix;
    std::vector<std::string> grid;
    const auto encode = [](const RealOperand &value) -> std::string {
        const double *number = std::get_if<double>(&value);
        return number ? formatReal(*number) : " " + formatFixedPoint(std::get<FixedPointReal>(value));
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
    writeSignedInt(static_cast<int>(calibration.selection));
    for (const std::string & value : prefix)
        writeString(value);
    writeSignedInt(static_cast<int>(calibration.lookupTables[0].size()));
    for (const auto &table : calibration.lookupTables)
        for (const std::array<std::uint32_t, 2> &entry : table)
            for (std::uint32_t value : entry)
                writeUnsignedColorValue(value);
    writeSignedInt(static_cast<int>(calibration.gridLocations.size()));
    for (const DirectColor &value : calibration.gridLocations)
        writeDirectColor(value);
    for (const std::string & value : grid)
        writeString(value);
    flushElement();
}

void ClearTextMetafileWriter::colorModel(ColorModel model)
{
    validateColorModel(model);
    startElement(1, ColorModelId);
    writeSignedInt(static_cast<int>(model));
    flushElement();
    m_colorModel = model;
    m_hasColorModel = true;
}

void ClearTextMetafileWriter::colorValueExtent(const std::array<ColorScaleOffset, 3> &components)
{
    if (colorExtentUsesComponents(m_colorModel))
        throw std::logic_error("The colour model requires minimum and maximum direct colours");
    std::array<std::string, 6> encoded;
    std::size_t position = 0;
    for (const ColorScaleOffset &component : components)
    {
        for (const RealOperand *operand : {&component.scale, &component.offset})
        {
            const double *number = std::get_if<double>(operand);
            encoded[position++] = number ? formatReal(*number) : " " + formatFixedPoint(std::get<FixedPointReal>(*operand));
        }
    }
    startElement(1, CVExtent);
    for (const std::string &value : encoded)
        writeString(value);
    flushElement();
}

void ClearTextMetafileWriter::colorValueExtent(DirectColor minimum, DirectColor maximum)
{
    if (!colorExtentUsesComponents(m_colorModel))
        throw std::logic_error("The colour model requires a scale and offset extent");
    validateDirectColor(minimum, m_colorComponentLimit);
    validateDirectColor(maximum, m_colorComponentLimit);
    startElement(1, CVExtent);
    writeDirectColor(minimum);
    writeDirectColor(maximum);
    flushElement();
    setColorExtent(minimum, maximum);
}

void ClearTextMetafileWriter::metafileElementList()
{
    metafileElementList(element_list);
}

void ClearTextMetafileWriter::metafileElementList(const std::vector<ElementId> &elements)
{
    metafileElementListEntries({elements.begin(), elements.end()});
}

void ClearTextMetafileWriter::metafileElementListEntries(const std::vector<MetafileElementEntry> &entries)
{
    const int required = validateElementList(entries);
    std::vector<const char *> names;
    names.reserve(entries.size());
    for (const MetafileElementEntry &entry : entries)
    {
        if (const ElementId *element = std::get_if<ElementId>(&entry))
            names.push_back(clearTextElementName(*element));
        else
            names.push_back(clearTextMetafileElementSetName(std::get<MetafileElementSet>(entry)));
    }

    startElement(1, (int) MfElList);
    appendBufferByte(' ');
    appendBufferByte(quoteChar);
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        if (i != 0)
            appendBufferByte(' ');
        writeString(names[i]);
    }
    appendBufferByte(quoteChar);
    flushElement();
    m_requiredMetafileVersion = std::max(m_requiredMetafileVersion, required);
}

void ClearTextMetafileWriter::metafileDefaultsReplacement(const std::function<void(MetafileWriter &)> &write)
{
    const VdcRealRange previous = m_vdcRealRange;
    std::string payload;
    try
    {
        payload = captureDefaults(write);
    }
    catch (...)
    {
        m_vdcRealRange = previous;
        throw;
    }
    m_defaultVdcRealRange = m_vdcRealRange;
    startElement(1, MfDefRep);
    flushElement();
    for (char byte : payload)
        appendBufferByte(byte);
    flushBuffer();
    writeString("EndMFDefaults");
    flushElement();
}

void ClearTextMetafileWriter::fontList(const std::vector<std::string> &fonts)
{
    startElement(1, FontList);
    for (std::size_t i = 0; i < fonts.size(); ++i)
    {
        if (i != 0)
            appendBufferByte(',');
        writeQuotedString(fonts[i]);
    }
    flushElement();
    m_fontCount = fonts.size();
}

void ClearTextMetafileWriter::fontProperties(const std::vector<FontProperty> &properties)
{
    if (properties.empty())
        throw std::invalid_argument("At least one font property is required");
    std::vector<std::string> records;
    for (const FontProperty &property : properties)
    {
        if (!validFontProperty(property, m_fontCount))
            throw std::invalid_argument("Invalid font property or undefined font");
        if (property.indicator > INT32_MAX
            || property.priority > INT32_MAX)
            throw std::out_of_range("Font property exceeds its precision");
        records.push_back(encodeStructuredDataRecord(property.value));
    }

    startElement(1, FontPropertiesId);
    for (std::size_t i = 0; i < properties.size(); ++i)
    {
        writeSignedInt(static_cast<int>(properties[i].indicator));
        writeSignedInt(static_cast<int>(properties[i].priority));
        writeQuotedString(records[i]);
    }
    flushElement();
}

void ClearTextMetafileWriter::glyphMapping(const GlyphMapping &mapping)
{
    if (!validGlyphMapping(mapping, m_characterSetCount))
        throw std::invalid_argument("Invalid glyph mapping or character set index");
    if (mapping.characterSetIndex > INT32_MAX
        || mapping.octetsPerCode > INT32_MAX)
        throw std::out_of_range("Glyph mapping exceeds its precision");

    std::string record = "18 " + std::to_string(2 * mapping.runs.size());
    StructuredDataRecord glyphNames{{{SdrType::Unsigned32, {}}}};
    for (const GlyphRun &run : mapping.runs)
    {
        record += " " + std::to_string(run.count) + " " + decimalGlyphCode(run.firstCode);
        glyphNames.members[0].values.emplace_back(static_cast<std::uint64_t>(run.firstGlyph));
    }
    record += " " + encodeStructuredDataRecord(glyphNames);
    if (record.size() > maxSdrBytes)
        throw std::length_error("Glyph mapping record exceeds SDR byte limit");

    startElement(1, GlyphMappingId);
    writeSignedInt(static_cast<int>(mapping.characterSetIndex));
    writeString(" ");
    writeString(characterSetTypeNames[static_cast<std::size_t>(mapping.basisSet.type)]);
    writeQuotedString(mapping.basisSet.designation);
    writeSignedInt(static_cast<int>(mapping.octetsPerCode));
    writeSignedInt(1);
    writeQuotedString(record);
    flushElement();
    m_glyphIndices.insert(mapping.characterSetIndex);
}

void ClearTextMetafileWriter::characterSetList(const std::vector<CharacterSetDesignator> &sets)
{
    validateCharacterSetList(sets);
    if (!m_glyphIndices.empty() && static_cast<std::uint64_t>(*m_glyphIndices.begin()) <= sets.size())
        throw std::invalid_argument("Character set list overlaps a glyph mapping");
    startElement(1, CharList);
    for (std::size_t index = 0; index < sets.size(); ++index)
    {
        if (index != 0)
            appendBufferByte(',');
        appendBufferByte(' ');
        writeString(characterSetTypeNames[static_cast<std::size_t>(sets[index].type)]);
        writeQuotedString(sets[index].designation);
    }
    flushElement();
    m_characterSetCount = sets.size();
}

void ClearTextMetafileWriter::characterSetIndex(int index)
{
    if (index <= 0)
        throw std::invalid_argument("A character set index must be positive");
    writeIndexAttribute(CSetIndex, index);
}

void ClearTextMetafileWriter::alternateCharacterSetIndex(int index)
{
    if (index <= 0)
        throw std::invalid_argument("A character set index must be positive");
    writeIndexAttribute(AltCSetIndex, index);
}

void ClearTextMetafileWriter::characterCodingAnnouncer(CharCodeAnnouncer value)
{
    validateCharacterCoding(value);
    static const char *const announcerNames[] = {
        "Basic7Bit",
        "Basic8Bit",
        "Extd7Bit",
        "Extd8Bit"
    };
    startElement(1, (int) CharAnnounce);

    appendBufferByte(' ');
    writeString(announcerNames[static_cast<int>(value)]);

    flushElement();
}

void ClearTextMetafileWriter::textRepresentation(int index, int fontIndex, TextPrecision precision, const RealOperand &expansion,
        const RealOperand &spacing, const ColorValue &color)
{
    const int ordinal = static_cast<int>(precision);
    if (index <= 0 || fontIndex <= 0 || ordinal < 0 || ordinal > 2 || isNegativeVdc(expansion))
        throw std::invalid_argument("Invalid text representation operand");
    validateColorOperand(color, m_modes.color == ColorMode::Indexed ? m_colorIndexLimit : m_colorComponentLimit);
    constexpr const char *names[] = {" String", " Char", " Stroke"};
    const auto format = [](const RealOperand &value) {
        if (const double *real = std::get_if<double>(&value))
            return formatReal(*real);
        return " " + formatFixedPoint(std::get<FixedPointReal>(value));
    };
    const std::string expansionToken = format(expansion);
    const std::string spacingToken = format(spacing);
    startElement(2, TRep);
    writeSignedInt(index);
    writeSignedInt(fontIndex);
    writeString(names[ordinal]);
    writeString(expansionToken.c_str());
    writeString(spacingToken.c_str());
    writeColorOperand(color);
    flushElement();
}

void ClearTextMetafileWriter::fillRepresentation(int index, InteriorStyle style, const ColorValue &color, int hatchIndex, int patternIndex)
{
    const int ordinal = static_cast<int>(style);
    if (index <= 0 || patternIndex <= 0 || hatchIndex == 0 || ordinal < 0 || ordinal > maximumInteriorStyle(m_metafileVersion))
        throw std::invalid_argument("Invalid fill representation operand");
    validateColorOperand(color, m_modes.color == ColorMode::Indexed ? m_colorIndexLimit : m_colorComponentLimit);
    const char *name = interiorStyleName(style, m_metafileVersion);
    startElement(2, FRep);
    writeSignedInt(index);
    writeString(name);
    writeColorOperand(color);
    writeSignedInt(hatchIndex);
    writeSignedInt(patternIndex);
    flushElement();
}

void ClearTextMetafileWriter::lineRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color)
{
    writeBundleRepresentation(LRep, m_modes.lineWidth, bundleIndex, type, size, color);
}

void ClearTextMetafileWriter::markerRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color)
{
    writeBundleRepresentation(MRep, m_modes.markerSize, bundleIndex, type, size, color);
}

void ClearTextMetafileWriter::edgeRepresentation(int bundleIndex, int type, const BundleSize &size, const ColorValue &color)
{
    writeBundleRepresentation(ERep, m_modes.edgeWidth, bundleIndex, type, size, color);
}

void ClearTextMetafileWriter::deviceViewport(Point<int> first, Point<int> second)
{
    requireViewportReal(false);
    startElement(2, DevVP);
    writeIntPoint(first.x, first.y);
    writeIntPoint(second.x, second.y);
    flushElement();
}

void ClearTextMetafileWriter::deviceViewportReal(const RealViewportPoint &first, const RealViewportPoint &second)
{
    requireViewportReal(true);
    const auto format = [](const RealVdcCoordinate &value) -> std::string {
        if (const double *real = std::get_if<double>(&value))
            return formatReal(*real).substr(1);
        return formatFixedPoint(std::get<FixedPointReal>(value));
    };
    const std::string firstToken = " " + format(first.x) + "," + format(first.y);
    const std::string secondToken = " " + format(second.x) + "," + format(second.y);
    startElement(2, DevVP);
    writeString(firstToken.c_str());
    writeString(secondToken.c_str());
    flushElement();
}

void ClearTextMetafileWriter::deviceViewportSpecificationMode(DeviceViewportMode mode, double scaleFactor)
{
    const char *name = viewportModeName(mode);
    const std::string scale = formatReal(scaleFactor);
    startElement(2, DevVPMode);
    writeString(name);
    writeString(scale.c_str());
    flushElement();
    m_modes.viewport = mode;
}

void ClearTextMetafileWriter::deviceViewportMapping(bool forceIsotropic, ViewportHorizontalAlignment horizontal,
        ViewportVerticalAlignment vertical)
{
    const char *horizontalToken = viewportHorizontalName(horizontal);
    const char *verticalToken = viewportVerticalName(vertical);
    startElement(2, DevVPMap);
    writeString(forceIsotropic ? " Forced" : " NotForced");
    writeString(horizontalToken);
    writeString(verticalToken);
    flushElement();
}

void ClearTextMetafileWriter::scalingMode(ScalingMode mode, float value)
{
    if (value < 0)
        throw std::out_of_range("Size must be nonnegative");
    const std::string scale = formatReal(value);

    startElement(2, (int) ScalMode);

    writeString(mode == ScalingMode::Metric ? " Metric" : " Abstract");
    writeString(scale.c_str());

    flushElement();
}

void ClearTextMetafileWriter::colorSelectionMode(ColorMode mode)
{
    if (mode != ColorMode::Indexed && mode != ColorMode::Direct)
        throw std::invalid_argument("Invalid colour selection mode");
    startElement(2, ColSelMode);
    writeString(mode == ColorMode::Indexed ? " Indexed" : " Direct");
    flushElement();
    m_modes.color = mode;
}

void ClearTextMetafileWriter::writeSizeMode(int elementCode, SpecificationMode mode)
{
    validateSizeMode(mode);
    startElement(2, elementCode);
    static const char *const names[] = {" Abs", " Scaled", " Fractional", " MM"};
    writeString(names[static_cast<int>(mode)]);
    flushElement();
}

void ClearTextMetafileWriter::lineWidthSpecificationMode(SpecificationMode mode)
{
    writeSizeMode(LWidSpecMode, mode);
    m_modes.lineWidth = mode;
}

void ClearTextMetafileWriter::markerSizeSpecificationMode(SpecificationMode mode)
{
    writeSizeMode(MarkSizSpecMode, mode);
    m_modes.markerSize = mode;
}

void ClearTextMetafileWriter::edgeWidthSpecificationMode(SpecificationMode mode)
{
    writeSizeMode(EdWidSpecMode, mode);
    m_modes.edgeWidth = mode;
}

void ClearTextMetafileWriter::vdcExtent(int llx, int lly, int urx, int ury)
{
    const Point<int> corners[]{{llx, lly}, {urx, ury}};
    writeIntegerPoints(2, cgm_class_2::vdcExtent, corners, 2);
}

void ClearTextMetafileWriter::vdcExtentReal(const RealVdcPoint &first, const RealVdcPoint &second)
{
    const RealVdcPoint corners[]{first, second};
    writeRealPoints(2, cgm_class_2::vdcExtent, corners, 2);
}

void ClearTextMetafileWriter::backgroundColor(int red, int green, int blue)
{
    backgroundColor({checkedColorValue(red), checkedColorValue(green), checkedColorValue(blue)});
}

void ClearTextMetafileWriter::backgroundColor(DirectColor color)
{
    validateDirectColor(color, m_colorComponentLimit);
    startElement(2, BackCol);
    writeDirectColor(color);
    flushElement();
}

void ClearTextMetafileWriter::vdcIntegerPrecisionClearText(int min, int max)
{
    startElement(3, (int) vdcIntPrec);

    writeSignedInt(min);
    writeSignedInt(max);

    flushElement();
}

void ClearTextMetafileWriter::vdcRealPrecisionClearText(double minimum, double maximum, int digits)
{
    if (minimum > maximum || digits < 1)
        throw std::invalid_argument("Invalid clear-text VDC real precision");

    const std::string minimumToken = formatReal(minimum);
    const std::string maximumToken = formatReal(maximum);
    startElement(3, vdcRPrec);
    writeString(minimumToken.c_str());
    writeString(maximumToken.c_str());
    writeSignedInt(digits);
    flushElement();
    m_vdcRealRange.minimum = minimum;
    m_vdcRealRange.maximum = maximum;
}

void ClearTextMetafileWriter::vdcIntegerPrecisionBinary(int value)
{
    throw std::runtime_error("Unsupported method");
}

void ClearTextMetafileWriter::clipRectangle(int llx, int lly, int urx, int ury)
{
    const Point<int> corners[]{{llx, lly}, {urx, ury}};
    writeIntegerPoints(3, ClipRect, corners, 2);
}

void ClearTextMetafileWriter::clipRectangleReal(const RealVdcPoint &first, const RealVdcPoint &second)
{
    const RealVdcPoint corners[]{first, second};
    writeRealPoints(3, ClipRect, corners, 2);
}

void ClearTextMetafileWriter::clipIndicator(bool enabled)
{
    startElement(3, (int) ClipIndic);

    writeString(enabled ? " On" : " Off");

    flushElement();
}

void ClearTextMetafileWriter::startPointList(int elementClass, int elementCode, bool incremental)
{
    if (!incremental)
    {
        startElement(elementClass, elementCode);
        return;
    }
    const std::string name = "Incr" + std::string(cgmt_gprim[elementCode]);
    prepareElement(elementClass, elementCode);
    writeString(name.c_str());
}

void ClearTextMetafileWriter::writeIntegerPoints(int elementClass, int elementCode,
    const Point<int> *points, std::size_t count, bool incremental,
    std::optional<int> radius, std::optional<ArcClosure> closure)
{
    const char *closeToken = closure ? arcClosureName(*closure) : nullptr;
    if (m_vdcType != VdcType::Integer)
        throw std::logic_error("Integer coordinates require integer VDC TYPE");
    if (radius && *radius < 0)
        throw std::invalid_argument("Radius must be nonnegative");
    startPointList(elementClass, elementCode, incremental);
    for (std::size_t i = 0; i < count; ++i)
        writeIntPoint(points[i].x, points[i].y);
    if (radius)
        writeSignedInt(*radius);
    if (closeToken)
        writeString(closeToken);
    flushElement();
}

void ClearTextMetafileWriter::polyline(const std::vector<Point<int>> &points)
{
    writeIntegerPoints(4, PolyLine, points.data(), points.size());
}

std::string ClearTextMetafileWriter::formatVdcPoint(const RealVdcPoint &point) const
{
    return " " + formatVdcCoordinate(point.x) + "," + formatVdcCoordinate(point.y);
}

void ClearTextMetafileWriter::writeRealPoints(int elementClass, int elementCode,
    const RealVdcPoint *points, std::size_t count, bool incremental,
    std::optional<RealVdcCoordinate> radius, std::optional<ArcClosure> closure)
{
    const char *closeToken = closure ? arcClosureName(*closure) : nullptr;
    if (m_vdcType != VdcType::Real)
        throw std::logic_error("Real coordinates require real VDC TYPE");

    std::optional<std::string> radiusToken;
    if (radius)
    {
        if (isNegativeVdc(*radius))
            throw std::invalid_argument("Radius must be nonnegative");
        radiusToken = " " + formatVdcCoordinate(*radius);
    }
    std::vector<std::string> tokens;
    tokens.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
        tokens.push_back(formatVdcPoint(points[i]));

    startPointList(elementClass, elementCode, incremental);
    for (const std::string &token : tokens)
        writeString(token.c_str());
    if (radiusToken)
        writeString(radiusToken->c_str());
    if (closeToken)
        writeString(closeToken);
    flushElement();
}

void ClearTextMetafileWriter::polylineReal(const std::vector<RealVdcPoint> &points)
{
    if (points.size() < 2)
        throw std::invalid_argument("A polyline requires at least two points");
    writeRealPoints(4, PolyLine, points.data(), points.size());
}

void ClearTextMetafileWriter::polymarker(const std::vector<Point<int>> &points)
{
    if (points.empty())
        throw std::invalid_argument("A polymarker requires at least one point");
    writeIntegerPoints(4, PolyMarker, points.data(), points.size());
}

void ClearTextMetafileWriter::polymarkerReal(const std::vector<RealVdcPoint> &points)
{
    if (points.size() < 1)
        throw std::invalid_argument("A polymarker requires at least one point");
    writeRealPoints(4, PolyMarker, points.data(), points.size());
}

void ClearTextMetafileWriter::text(Point<int> point, TextFlag flag, std::string_view text)
{
    requireVdcType(VdcType::Integer);
    validateTextFlag(flag);
    startElement(4, Text);
    writeIntPoint(point.x, point.y);
    writeTextTail(flag, text);
}

void ClearTextMetafileWriter::textReal(const RealVdcPoint &point, TextFlag flag, std::string_view text)
{
    requireVdcType(VdcType::Real);
    const std::string token = formatVdcPoint(point);
    validateTextFlag(flag);
    startElement(4, Text);
    writeString(token.c_str());
    writeTextTail(flag, text);
}

void ClearTextMetafileWriter::restrictedText(int width, int height, Point<int> position, TextFlag flag, std::string_view text)
{
    validateTextFlag(flag);
    requireVdcType(VdcType::Integer);
    if (width < 0 || height < 0)
        throw std::invalid_argument("Restricted text dimensions must be nonnegative");
    startElement(4, Rex_Text);
    writeSignedInt(width);
    writeSignedInt(height);
    writeIntPoint(position.x, position.y);
    writeTextTail(flag, text);
}

void ClearTextMetafileWriter::restrictedTextReal(const RealVdcCoordinate &width, const RealVdcCoordinate &height,
        const RealVdcPoint &position, TextFlag flag, std::string_view text)
{
    validateTextFlag(flag);
    requireVdcType(VdcType::Real);
    if (isNegativeVdc(width) || isNegativeVdc(height))
        throw std::invalid_argument("Restricted text dimensions must be nonnegative");
    const std::string widthToken = " " + formatVdcCoordinate(width);
    const std::string heightToken = " " + formatVdcCoordinate(height);
    const std::string point = formatVdcPoint(position);
    startElement(4, Rex_Text);
    writeString(widthToken.c_str());
    writeString(heightToken.c_str());
    writeString(point.c_str());
    writeTextTail(flag, text);
}

void ClearTextMetafileWriter::appendText(TextFlag flag, std::string_view text)
{
    validateTextFlag(flag);
    if (flag == TextFlag::Final && !m_applications.finalAppendAllowed())
        throw std::logic_error("An application structure substring must leave text open");
    startElement(4, App_Text);
    writeTextTail(flag, text);
}

void ClearTextMetafileWriter::writeTextTail(TextFlag flag, std::string_view text)
{
    writeString(flag == TextFlag::Final ? " Final" : " NotFinal");

    writeQuotedString(text);

    flushElement();
    m_textOpen = flag == TextFlag::NotFinal;
}

void ClearTextMetafileWriter::polygon(const std::vector<Point<int>> &points)
{
    if (points.size() < 3)
        throw std::invalid_argument("A polygon requires at least three points");
    writeIntegerPoints(4, C_Polygon, points.data(), points.size());
}

void ClearTextMetafileWriter::disjointPolyline(const std::vector<Point<int>> &endpoints)
{
    validateDisjointPointCount(endpoints.size());
    writeIntegerPoints(4, Dis_Poly, endpoints.data(), endpoints.size());
}

void ClearTextMetafileWriter::disjointPolylineReal(const std::vector<RealVdcPoint> &endpoints)
{
    validateDisjointPointCount(endpoints.size());
    writeRealPoints(4, Dis_Poly, endpoints.data(), endpoints.size());
}

void ClearTextMetafileWriter::polygonSet(const std::vector<PolygonVertex<int>> &vertices)
{
    writePolygonSet(vertices, false);
}

void ClearTextMetafileWriter::writePolygonSet(const std::vector<PolygonVertex<int>> &vertices, bool incremental)
{
    requireVdcType(VdcType::Integer);
    validatePolygonVertexCount(vertices.size());
    for (const PolygonVertex<int> &vertex : vertices)
        polygonEdgeName(vertex.edge);
    startPointList(4, Poly_Set, incremental);
    for (const PolygonVertex<int> &vertex : vertices)
    {
        writeIntPoint(vertex.point.x, vertex.point.y);
        writeString(polygonEdgeName(vertex.edge));
    }
    flushElement();
}

void ClearTextMetafileWriter::polygonSetReal(const std::vector<PolygonVertex<RealVdcCoordinate>> &vertices)
{
    writePolygonSet(vertices, false);
}

void ClearTextMetafileWriter::writePolygonSet(const std::vector<PolygonVertex<RealVdcCoordinate>> &vertices, bool incremental)
{
    requireVdcType(VdcType::Real);
    validatePolygonVertexCount(vertices.size());
    std::vector<std::string> points;
    points.reserve(vertices.size());
    for (const PolygonVertex<RealVdcCoordinate> &vertex : vertices)
    {
        polygonEdgeName(vertex.edge);
        points.push_back(formatVdcPoint(vertex.point));
    }
    startPointList(4, Poly_Set, incremental);
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        writeString(points[i].c_str());
        writeString(polygonEdgeName(vertices[i].edge));
    }
    flushElement();
}

template<typename Entry>
static std::vector<Entry> incrementalEntries(const IncrementalList<Entry> &list)
{
    std::vector<Entry> entries;
    entries.reserve(list.deltas.size() + 1);
    entries.push_back(list.first);
    entries.insert(entries.end(), list.deltas.begin(), list.deltas.end());
    return entries;
}

void ClearTextMetafileWriter::polylineIncremental(const IncrementalList<Point<int>> &list)
{
    const std::vector<Point<int>> points = incrementalEntries(list);
    if (points.size() < 2)
        throw std::invalid_argument("Too few points for an incremental primitive");
    writeIntegerPoints(4, PolyLine, points.data(), points.size(), true);
}

void ClearTextMetafileWriter::polylineIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list)
{
    const std::vector<Point<RealVdcCoordinate>> points = incrementalEntries(list);
    if (points.size() < 2)
        throw std::invalid_argument("Too few points for an incremental primitive");
    writeRealPoints(4, PolyLine, points.data(), points.size(), true);
}

void ClearTextMetafileWriter::disjointPolylineIncremental(const IncrementalList<Point<int>> &list)
{
    const std::vector<Point<int>> points = incrementalEntries(list);
    validateDisjointPointCount(points.size());
    writeIntegerPoints(4, Dis_Poly, points.data(), points.size(), true);
}

void ClearTextMetafileWriter::disjointPolylineIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list)
{
    const std::vector<Point<RealVdcCoordinate>> points = incrementalEntries(list);
    validateDisjointPointCount(points.size());
    writeRealPoints(4, Dis_Poly, points.data(), points.size(), true);
}

void ClearTextMetafileWriter::polymarkerIncremental(const IncrementalList<Point<int>> &list)
{
    const std::vector<Point<int>> points = incrementalEntries(list);
    writeIntegerPoints(4, PolyMarker, points.data(), points.size(), true);
}

void ClearTextMetafileWriter::polymarkerIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list)
{
    const std::vector<Point<RealVdcCoordinate>> points = incrementalEntries(list);
    writeRealPoints(4, PolyMarker, points.data(), points.size(), true);
}

void ClearTextMetafileWriter::polygonIncremental(const IncrementalList<Point<int>> &list)
{
    const std::vector<Point<int>> points = incrementalEntries(list);
    if (points.size() < 3)
        throw std::invalid_argument("Too few points for an incremental primitive");
    writeIntegerPoints(4, C_Polygon, points.data(), points.size(), true);
}

void ClearTextMetafileWriter::polygonIncrementalReal(const IncrementalList<Point<RealVdcCoordinate>> &list)
{
    const std::vector<Point<RealVdcCoordinate>> points = incrementalEntries(list);
    if (points.size() < 3)
        throw std::invalid_argument("Too few points for an incremental primitive");
    writeRealPoints(4, C_Polygon, points.data(), points.size(), true);
}

void ClearTextMetafileWriter::polygonSetIncremental(const IncrementalList<PolygonVertex<int>> &list)
{
    writePolygonSet(incrementalEntries(list), true);
}

void ClearTextMetafileWriter::polygonSetIncrementalReal(const IncrementalList<PolygonVertex<RealVdcCoordinate>> &list)
{
    writePolygonSet(incrementalEntries(list), true);
}

void ClearTextMetafileWriter::circularArcThreePoint(Point<int> start, Point<int> intermediate, Point<int> end,
        std::optional<ArcClosure> closure)
{
    const Point<int> points[] = {start, intermediate, end};
    writeIntegerPoints(4, closure ? Circ_3_Close : Circ_3,
        points, std::size(points), false, std::nullopt, closure);
}

void ClearTextMetafileWriter::circularArcCenterReversed(Point<int> center, Point<int> startVector, Point<int> endVector, int radius)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    const Point<int> points[] = {center, startVector, endVector};
    writeIntegerPoints(4, Circ_C_Reversed, points, std::size(points), false, radius);
}

void ClearTextMetafileWriter::circularArcCenterReversedReal(const RealVdcPoint &center, const RealVdcPoint &startVector,
        const RealVdcPoint &endVector, const RealVdcCoordinate &radius)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    const RealVdcPoint points[] = {center, startVector, endVector};
    writeRealPoints(4, Circ_C_Reversed, points, std::size(points), false, radius);
}

void ClearTextMetafileWriter::writeGdp(int identifier, const std::vector<std::string> &points, std::string_view record)
{
    startElement(4, Gen_D_Prim);
    writeSignedInt(identifier);
    for (const std::string &point : points)
        writeString(point.c_str());
    writeQuotedString(record);
    flushElement();
}

void ClearTextMetafileWriter::generalizedDrawingPrimitive(int identifier, const std::vector<Point<int>> &points,
        std::string_view record)
{
    requireVdcType(VdcType::Integer);
    std::vector<std::string> tokens;
    tokens.reserve(points.size());
    for (const Point<int> &point : points)
        tokens.push_back(formatIntegerPoint(point));
    writeGdp(identifier, tokens, record);
}

void ClearTextMetafileWriter::generalizedDrawingPrimitiveReal(int identifier, const std::vector<RealVdcPoint> &points,
        std::string_view record)
{
    requireVdcType(VdcType::Real);
    std::vector<std::string> tokens;
    tokens.reserve(points.size());
    for (const RealVdcPoint &point : points)
        tokens.push_back(formatVdcPoint(point));
    writeGdp(identifier, tokens, record);
}

std::string ClearTextMetafileWriter::encodeStructuredDataRecord(const StructuredDataRecord &record) const
{
    try
    {
        return encodeSdr(record, quoteChar, 0);
    }
    catch (const std::bad_variant_access &)
    {
        throw std::invalid_argument("SDR value does not match its member type");
    }
}

std::string ClearTextMetafileWriter::encodeSdr(const StructuredDataRecord &record, char outerQuote, std::size_t depth) const
{
    if (depth >= maxSdrDepth)
        throw std::length_error("SDR nesting limit exceeded");
    const char quote = outerQuote == '"' ? '\'' : '"';
    std::string result;
    for (const SdrMember &member : record.members)
    {
        const int type = static_cast<int>(member.type);
        if (type < 1 || type > 22 || type == 7)
            throw std::invalid_argument("Invalid SDR member type");
        if (!result.empty())
            result += ' ';
        result += std::to_string(type) + " " + std::to_string(member.values.size());
        for (const SdrValue &value : member.values)
        {
            result += ' ';
            result += formatSdrOperand(member.type, value, quote, depth);
            if (result.size() > maxSdrBytes)
                throw std::length_error("SDR byte limit exceeded");
        }
        if (result.size() > maxSdrBytes)
            throw std::length_error("SDR byte limit exceeded");
    }
    return result;
}

std::string ClearTextMetafileWriter::formatSdrOperand(SdrType type, const SdrValue &value, char quote, std::size_t depth) const
{
    const auto integer = [&value](std::int64_t minimum, std::int64_t maximum) {
        const std::int64_t number = std::get<std::int64_t>(value);
        if (number < minimum || number > maximum)
            throw std::out_of_range("SDR integer exceeds its precision");
        return std::to_string(number);
    };
    const auto unsignedInteger = [&value](std::uint64_t maximum) {
        const std::uint64_t number = std::get<std::uint64_t>(value);
        if (number > maximum)
            throw std::out_of_range("SDR unsigned integer exceeds its precision");
        return std::to_string(number);
    };
    const auto real = [this, &value](bool vdc) {
        const RealOperand &operand = std::get<RealOperand>(value);
        if (vdc)
            return formatVdcCoordinate(operand);
        if (const double *number = std::get_if<double>(&operand))
            return formatReal(*number).substr(1);
        return formatFixedPoint(std::get<FixedPointReal>(operand));
    };

    switch (type)
    {
    case SdrType::Record:
    {
        const std::shared_ptr<const StructuredDataRecord> &nested = std::get<std::shared_ptr<const StructuredDataRecord>>(value);
        if (!nested)
            throw std::invalid_argument("An SDR operand requires a record");
        return quotedSdrString(encodeSdr(*nested, quote, depth + 1), quote);
    }
    case SdrType::ColorIndex:
    {
        const ColorIndex index = std::get<ColorIndex>(value);
        validateColorIndex(index, m_colorIndexLimit);
        return std::to_string(index.value);
    }
    case SdrType::DirectColor:
    {
        const DirectColor color = std::get<DirectColor>(value);
        validateDirectColor(color, m_colorComponentLimit);
        std::string encoded = std::to_string(color.red) + " " + std::to_string(color.green) + " " + std::to_string(color.blue);
        if (color.black)
            encoded += " " + std::to_string(*color.black);
        return encoded;
    }
    case SdrType::Name: return integer(m_nameMinimum, m_nameMaximum);
    case SdrType::Enumeration:
    {
        const std::string &name = std::get<std::string>(value);
        if (name.empty() || name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos)
            throw std::invalid_argument("Invalid clear-text SDR enumeration");
        return name;
    }
    case SdrType::Integer:
    case SdrType::Index: return std::to_string(std::get<std::int64_t>(value));
    case SdrType::Integer8: return integer(-128, 127);
    case SdrType::Integer16: return integer(-32768, 32767);
    case SdrType::Integer32: return integer(INT32_MIN, INT32_MAX);
    case SdrType::Real: return real(false);
    case SdrType::String:
    case SdrType::FixedString: return quotedSdrString(std::get<std::string>(value), quote);
    case SdrType::ViewportCoordinate:
        return m_modes.viewport == DeviceViewportMode::Fraction ? real(false) : std::to_string(std::get<std::int64_t>(value));
    case SdrType::Vdc:
        return m_vdcType == VdcType::Real ? real(true) : std::to_string(std::get<std::int64_t>(value));
    case SdrType::ColorComponent: return unsignedInteger(m_colorComponentLimit);
    case SdrType::Unsigned8: return unsignedInteger(UINT8_MAX);
    case SdrType::Unsigned16: return unsignedInteger(UINT16_MAX);
    case SdrType::Unsigned32: return unsignedInteger(UINT32_MAX);
    default: throw std::invalid_argument("SDR operand requires element-specific framing");
    }
}

void ClearTextMetafileWriter::escape(int identifier, std::string_view record)
{
    startElement(6, C_Escape);
    writeSignedInt(identifier);
    writeQuotedString(record);
    flushElement();
}

void ClearTextMetafileWriter::message(MessageAction action, std::string_view text)
{
    validateMessageAction(action);
    startElement(7, Message);
    writeString(action == MessageAction::Action ? " Action" : " NoAction");
    writeQuotedString(text);
    flushElement();
}

void ClearTextMetafileWriter::applicationData(int identifier, std::string_view record)
{
    startElement(7, Ap_Data);
    writeSignedInt(identifier);
    writeQuotedString(record);
    flushElement();
}

void ClearTextMetafileWriter::circularArcCenter(Point<int> center, Point<int> startVector, Point<int> endVector,
        int radius, std::optional<ArcClosure> closure)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    const Point<int> points[] = {center, startVector, endVector};
    writeIntegerPoints(4, closure ? Circ_C_Close : Circ_Centre,
        points, std::size(points), false, radius, closure);
}

void ClearTextMetafileWriter::ellipticalArc(Point<int> center, Point<int> firstAxis, Point<int> secondAxis,
        Point<int> startVector, Point<int> endVector, std::optional<ArcClosure> closure)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    if (!distinctEllipsePoints(center, firstAxis, secondAxis))
        throw std::invalid_argument("Ellipse points must be distinct");
    const Point<int> points[] = {center, firstAxis, secondAxis, startVector, endVector};
    writeIntegerPoints(4, closure ? El_Arc_Close : Ellip_Arc,
        points, std::size(points), false, std::nullopt, closure);
}

void ClearTextMetafileWriter::circularArcThreePointReal(const RealVdcPoint & start, const RealVdcPoint & intermediate, const RealVdcPoint & end,
        std::optional<ArcClosure> closure)
{
    const RealVdcPoint points[] = {start, intermediate, end};
    writeRealPoints(4, closure ? Circ_3_Close : Circ_3,
        points, std::size(points), false, std::nullopt, closure);
}

void ClearTextMetafileWriter::circularArcCenterReal(const RealVdcPoint & center, const RealVdcPoint & startVector, const RealVdcPoint & endVector,
        const RealVdcCoordinate &radius, std::optional<ArcClosure> closure)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    const RealVdcPoint points[] = {center, startVector, endVector};
    writeRealPoints(4, closure ? Circ_C_Close : Circ_Centre,
        points, std::size(points), false, radius, closure);
}

void ClearTextMetafileWriter::ellipticalArcReal(const RealVdcPoint & center, const RealVdcPoint & firstAxis, const RealVdcPoint & secondAxis,
        const RealVdcPoint & startVector, const RealVdcPoint & endVector, std::optional<ArcClosure> closure)
{
    if (!nonzeroArcVectors(startVector, endVector))
        throw std::invalid_argument("Arc vectors must be nonzero");
    if (!distinctEllipsePoints(center, firstAxis, secondAxis))
        throw std::invalid_argument("Ellipse points must be distinct");
    const RealVdcPoint points[] = {center, firstAxis, secondAxis, startVector, endVector};
    writeRealPoints(4, closure ? El_Arc_Close : Ellip_Arc,
        points, std::size(points), false, std::nullopt, closure);
}

void ClearTextMetafileWriter::writeSpline(int id, const SplineCurve &curve, const std::vector<RealOperand> &weights)
{
    if (!validSpline(curve, id == NurbId, weights))
        throw std::invalid_argument("Invalid spline counts, knots, or parameter interval");
    if (curve.controlPoints.size() > static_cast<std::size_t>(INT32_MAX))
        throw std::out_of_range("Spline count exceeds integer precision");
    std::vector<std::string> encoded;
    for (const VdcPoint &point : curve.controlPoints)
        encoded.push_back(formatVdcOperandPoint(point));
    std::vector<std::string> knots;
    std::vector<std::string> encodedWeights;
    const auto real = [](const RealOperand &value) {
        const double *number = std::get_if<double>(&value);
        return number ? formatReal(*number) : " " + formatFixedPoint(std::get<FixedPointReal>(value));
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
    for (const std::string &point : encoded)
        writeString(point);
    for (const std::string & value : knots)
        writeString(value);
    for (const std::string & value : encodedWeights)
        writeString(value);
    flushElement();
}

void ClearTextMetafileWriter::nonUniformBSpline(const SplineCurve &curve)
{
    writeSpline(NubId, curve, {});
}

void ClearTextMetafileWriter::nonUniformRationalBSpline(const SplineCurve &curve, const std::vector<RealOperand> &weights)
{
    writeSpline(NurbId, curve, weights);
}

void ClearTextMetafileWriter::polyBezier(BezierContinuity continuity, const std::vector<VdcPoint> &points)
{
    if (!validBezier(continuity, points.size()))
        throw std::invalid_argument("Point count does not match Bezier continuity");
    std::vector<std::string> encoded;
    for (const VdcPoint &point : points)
        encoded.push_back(formatVdcOperandPoint(point));

    startElement(4, PolyBezierId);
    writeSignedInt(static_cast<int>(continuity));
    for (const std::string &point : encoded)
        writeString(point);
    flushElement();
}

void ClearTextMetafileWriter::symbolLibraryList(const std::vector<std::string> &libraries)
{
    if (libraries.empty())
        throw std::invalid_argument("A symbol library list must have at least one name");
    startElement(1, SymbolLibraryListId);
    for (const std::string &library : libraries)
        writeQuotedString(library);
    flushElement();
    m_symbolLibraryCount = libraries.size();
}

void ClearTextMetafileWriter::symbolLibraryIndex(int index)
{
    if (index <= 0 || static_cast<std::size_t>(index) > m_symbolLibraryCount)
        throw std::out_of_range("Symbol library index does not name a declared library");
    startElement(5, SymbolLibIndex);
    writeSignedInt(index);
    flushElement();
}

void ClearTextMetafileWriter::symbolColor(const ColorValue &color)
{
    writeColorAttribute(SymbolColorId, color);
}

void ClearTextMetafileWriter::symbolSize(SymbolScale scale, const NumericOperand &height, const NumericOperand &width)
{
    const int ordinal = static_cast<int>(scale);
    if (ordinal < 0 || ordinal > 2 || !positiveVdc(height) || !positiveVdc(width))
        throw std::invalid_argument("Invalid symbol scale or dimensions");
    const std::string encoded = formatVdcOperandPoint(vdcPair(height, width));
    startElement(5, SymbolSizeId);
    constexpr const char *names[]{" Height", " Width", " Both"};
    writeString(names[ordinal]);
    writeString(encoded);
    flushElement();
}

void ClearTextMetafileWriter::symbolOrientation(const VdcPoint &up, const VdcPoint &base)
{
    if (!validSymbolOrientation(up, base))
        throw std::invalid_argument("Symbol orientation requires non-collinear vectors");
    const std::string first = formatVdcOperandPoint(up);
    const std::string second = formatVdcOperandPoint(base);
    startElement(5, SymbolOrientationId);
    writeString(first);
    writeString(second);
    flushElement();
}

void ClearTextMetafileWriter::writeSymbols(int index, const std::vector<VdcPoint> &positions, bool incremental)
{
    if (index <= 0 || positions.empty())
        throw std::invalid_argument("Symbols require a positive index and at least one position");
    std::vector<std::string> encoded;
    for (const VdcPoint &point : positions)
        encoded.push_back(formatVdcOperandPoint(point));

    prepareElement(4, PolySymbolId);
    writeString(incremental ? "IncrSymbol" : "Symbol");
    writeSignedInt(index);
    for (const std::string &point : encoded)
        writeString(point);
    flushElement();
}

void ClearTextMetafileWriter::polySymbol(int index, const std::vector<VdcPoint> &positions)
{
    writeSymbols(index, positions, false);
}

void ClearTextMetafileWriter::polySymbolIncremental(int index, const IncrementalList<VdcPoint> &positions)
{
    writeSymbols(index, incrementalEntries(positions), true);
}

void ClearTextMetafileWriter::beginTileArray(const TileArrayDefinition &definition)
{
    if (!validTileArray(definition))
        throw std::invalid_argument("Invalid tile array directions, sizes, or image bounds");
    const TileArrayAxis &path = definition.path;
    const TileArrayAxis &line = definition.line;
    const std::array<std::int64_t, 8> integers{path.tiles, line.tiles, path.cellsPerTile, line.cellsPerTile,
        path.imageOffset, line.imageOffset, path.imageCells, line.imageCells};
    const std::string position = formatVdcOperandPoint(definition.position);
    const auto encode = [](const RealOperand &value) {
        const double *number = std::get_if<double>(&value);
        return number ? formatReal(*number) : " " + formatFixedPoint(std::get<FixedPointReal>(value));
    };
    const std::string pathSize = encode(path.cellSize);
    const std::string lineSize = encode(line.cellSize);

    startElement(0, B_TileArray);
    writeString(position);
    writeSignedInt(90 * static_cast<int>(definition.pathDirection));
    writeSignedInt(definition.lineDirection == TileLineDirection::Degrees90 ? 90 : 270);
    for (std::size_t i = 0; i < 4; ++i)
        writeSignedInt(static_cast<int>(integers[i]));
    writeString(pathSize);
    writeString(lineSize);
    for (std::size_t i = 4; i < integers.size(); ++i)
        writeSignedInt(static_cast<int>(integers[i]));
    flushElement();
    m_tileArray = definition;
    m_tilesRemaining = tileArrayCount(definition);
}

void ClearTextMetafileWriter::endTileArray()
{
    startElement(0, E_TileArray);
    flushElement();
}

void ClearTextMetafileWriter::bitonalTile(const BitonalTile &tile)
{
    writeTile(BitonalTileId, tile.payload, 0, &tile);
}

void ClearTextMetafileWriter::tile(const ColorTile &tile)
{
    writeTile(TileId, tile.payload, tile.localColorPrecision, nullptr);
}

void ClearTextMetafileWriter::writeTile(int id, const TilePayload &payload, std::int64_t precision, const BitonalTile *bitonal)
{
    if (!m_tileArray || m_tilesRemaining == 0)
        throw std::logic_error("Tile requires an open array with unused positions");
    const int method = static_cast<int>(payload.compression);
    if (precision < 0 || precision > UINT32_MAX)
        throw std::out_of_range("Tile colour precision exceeds the clear-text range");
    const std::uint32_t encodedPrecision = static_cast<std::uint32_t>(precision);
    TileColorFormat format{1, 1, 1};
    if (!bitonal)
    {
        const bool indexed = m_modes.color == ColorMode::Indexed;
        const std::uint32_t limit = rasterColorLimit(encodedPrecision);
        format = {static_cast<unsigned>(componentBitWidth(limit)),
            indexed ? 1u : static_cast<unsigned>(directColorComponentCount(m_colorModel)),
            indexed ? std::min(limit, m_maximumColorIndex.value_or(limit)) : limit};
    }
    validateTilePayload(payload, *m_tileArray, format, 1);
    if (bitonal)
    {
        const std::uint32_t limit = m_modes.color == ColorMode::Indexed ? m_colorIndexLimit : m_colorComponentLimit;
        validateColorOperand(bitonal->background, limit);
        validateColorOperand(bitonal->foreground, limit);
    }
    const std::string parameters = encodeStructuredDataRecord(payload.parameters);

    startElement(4, id);
    writeSignedInt(method);
    writeSignedInt(static_cast<int>(payload.rowPadding));
    if (bitonal)
    {
        writeColorOperand(bitonal->background);
        writeColorOperand(bitonal->foreground);
    }
    else
        writeUnsignedColorValue(encodedPrecision);
    writeQuotedString(parameters);
    constexpr char digits[] = "0123456789ABCDEF";
    const std::size_t count = payload.cells.bitCount / 4 + (payload.cells.bitCount % 4 != 0);
    for (std::size_t offset = 0; offset < count;)
    {
        std::string token(1, ' ');
        for (unsigned i = 0; offset < count && i < 16; ++i, ++offset)
        {
            const unsigned shift = offset % 2 == 0 ? 4 : 0;
            token += digits[(payload.cells.bytes[offset / 2] >> shift) & 15];
        }
        writeString(token);
    }
    flushElement();
}

void ClearTextMetafileWriter::beginApplicationStructure(std::string_view identifier, std::string_view type,
    ApplicationInheritance inheritance)
{
    if (!m_applications.canBegin(identifier, type, inheritance))
        throw std::invalid_argument("Invalid application structure identity or inheritance");
    startElement(0, B_Application);
    writeQuotedString(identifier);
    writeQuotedString(type);
    writeString(inheritance == ApplicationInheritance::StateList ? " StList" : " APS");
    flushElement();
    m_applications.begin(identifier, type, inheritance, m_textOpen);
    m_applicationModes.begin(m_applications.current(), m_modes);
    m_applicationVdc.begin(m_applications.current(), m_vdcRealRange);
}

void ClearTextMetafileWriter::applicationStructureAttribute(std::string_view type, const StructuredDataRecord &record)
{
    const std::string payload = encodeStructuredDataRecord(record);
    startElement(9, ApplicationAttributeId);
    writeQuotedString(type);
    writeQuotedString(payload);
    flushElement();
}

void ClearTextMetafileWriter::beginApplicationStructureBody()
{
    startElement(0, B_ApplicationBody);
    flushElement();
}

void ClearTextMetafileWriter::endApplicationStructure()
{
    startElement(0, E_Application);
    flushElement();
    m_applicationVdc.end(m_applications.current(), m_vdcRealRange);
    m_applicationModes.end(m_applications.current(), m_modes);
    m_applications.end();
}

void ClearTextMetafileWriter::writeConic(int id, std::initializer_list<VdcPoint> points)
{
    if (!validConicPoints(points))
        throw std::invalid_argument("Invalid conic points or direction vectors");
    std::vector<std::string> encoded;
    for (const VdcPoint &point : points)
        encoded.push_back(formatVdcOperandPoint(point));

    startElement(4, id);
    for (const std::string &point : encoded)
        writeString(point);
    flushElement();
}

void ClearTextMetafileWriter::hyperbolicArc(const VdcPoint &center, const VdcPoint &transverse,
    const VdcPoint &conjugate, const VdcPoint &startVector, const VdcPoint &endVector)
{
    writeConic(HyperbolicArcId, {center, transverse, conjugate, startVector, endVector});
}

void ClearTextMetafileWriter::parabolicArc(const VdcPoint &tangentIntersection, const VdcPoint &start, const VdcPoint &end)
{
    writeConic(ParabolicArcId, {tangentIntersection, start, end});
}

void ClearTextMetafileWriter::rectangle(Point<int> first, Point<int> second)
{
    const Point<int> points[] = {first, second};
    writeIntegerPoints(4, C_Rectangle, points, std::size(points));
}

void ClearTextMetafileWriter::rectangleReal(const RealVdcPoint &first, const RealVdcPoint &second)
{
    const RealVdcPoint points[] = {first, second};
    writeRealPoints(4, C_Rectangle, points, std::size(points));
}

void ClearTextMetafileWriter::circle(Point<int> center, int radius)
{
    writeIntegerPoints(4, Cgm_Circle, &center, 1, false, radius);
}

void ClearTextMetafileWriter::circleReal(const RealVdcPoint &center, const RealVdcCoordinate &radius)
{
    writeRealPoints(4, Cgm_Circle, &center, 1, false, radius);
}

void ClearTextMetafileWriter::ellipse(Point<int> center, Point<int> firstAxis, Point<int> secondAxis)
{
    if (!distinctEllipsePoints(center, firstAxis, secondAxis))
        throw std::invalid_argument("Ellipse points must be distinct");
    const Point<int> points[] = {center, firstAxis, secondAxis};
    writeIntegerPoints(4, C_Ellipse, points, std::size(points));
}

void ClearTextMetafileWriter::ellipseReal(const RealVdcPoint &center, const RealVdcPoint &firstAxis, const RealVdcPoint &secondAxis)
{
    if (!distinctEllipsePoints(center, firstAxis, secondAxis))
        throw std::invalid_argument("Ellipse points must be distinct");
    const RealVdcPoint points[] = {center, firstAxis, secondAxis};
    writeRealPoints(4, C_Ellipse, points, std::size(points));
}

void ClearTextMetafileWriter::polygonReal(const std::vector<RealVdcPoint> &points)
{
    if (points.size() < 3)
        throw std::invalid_argument("A polygon requires at least three points");
    writeRealPoints(4, C_Polygon, points.data(), points.size());
}

std::uint32_t ClearTextMetafileWriter::rasterColorLimit(std::uint32_t localPrecision) const
{
    if (localPrecision != 0)
        return localPrecision;
    return m_modes.color == ColorMode::Indexed ? m_colorIndexLimit : m_colorComponentLimit;
}

void ClearTextMetafileWriter::validateRasterGrid(const ColorGrid &grid) const
{
    if (gridCellCount(grid.columns, grid.rows) != grid.cells.size())
        throw std::invalid_argument("Invalid raster dimensions or data");
    for (const ColorValue &color : grid.cells)
        validateColorOperand(color, rasterColorLimit(grid.localPrecision));
}

void ClearTextMetafileWriter::validateRasterRows(const ColorRowGrid &grid) const
{
    if (!gridCellCount(grid.columns, grid.rows) || grid.rowCells.size() != static_cast<std::size_t>(grid.rows))
        throw std::invalid_argument("Invalid grouped cell array dimensions");
    for (const std::vector<ColorValue> &row : grid.rowCells)
    {
        if (row.empty() || row.size() > static_cast<std::size_t>(grid.columns))
            throw std::invalid_argument("Invalid grouped cell row length");
        for (const ColorValue &color : row)
            validateColorOperand(color, rasterColorLimit(grid.localPrecision));
    }
}

void ClearTextMetafileWriter::writeRasterDimensions(int columns, int rows, std::uint32_t localPrecision)
{
    writeSignedInt(columns);
    writeSignedInt(rows);
    writeUnsignedColorValue(localPrecision);
}

void ClearTextMetafileWriter::writeRasterRow(const ColorValue *cells, std::size_t count, bool grouped)
{
    finishLine();
    if (grouped)
        writeString(" (");
    for (std::size_t column = 0; column < count; ++column)
    {
        if (column != 0)
            appendBufferByte(',');
        if (const ColorIndex *index = std::get_if<ColorIndex>(&cells[column]))
            writeUnsignedColorValue(index->value);
        else
            writeDirectColor(std::get<DirectColor>(cells[column]));
    }
    if (grouped)
        appendBufferByte(')');
}

ClearTextMetafileWriter::CellOriginTokens ClearTextMetafileWriter::cellOriginTokens(
    Point<int> p, Point<int> q, Point<int> r) const
{
    requireVdcType(VdcType::Integer);
    return {formatIntegerPoint(p), formatIntegerPoint(q), formatIntegerPoint(r)};
}

ClearTextMetafileWriter::CellOriginTokens ClearTextMetafileWriter::cellOriginTokens(
    const RealVdcPoint &p, const RealVdcPoint &q, const RealVdcPoint &r) const
{
    requireVdcType(VdcType::Real);
    return {formatVdcPoint(p), formatVdcPoint(q), formatVdcPoint(r)};
}

void ClearTextMetafileWriter::writeCellOrigins(const CellOriginTokens &origins)
{
    startElement(4, (int) Cell_Array);
    for (const std::string &origin : origins)
        writeString(origin.c_str());
}

void ClearTextMetafileWriter::writeFlatCellArray(const CellOriginTokens &origins, const ColorGrid &grid)
{
    validateRasterGrid(grid);
    writeCellOrigins(origins);
    writeFlatRaster(grid);
}

void ClearTextMetafileWriter::writeFlatRaster(const ColorGrid &grid)
{
    writeRasterDimensions(grid.columns, grid.rows, grid.localPrecision);
    for (int row = 0; row < grid.rows; ++row)
        writeRasterRow(grid.cells.data() + static_cast<std::size_t>(row) * grid.columns, grid.columns, false);
    flushElement();
}

void ClearTextMetafileWriter::writeGroupedCellArray(const CellOriginTokens &origins, const ColorRowGrid &grid)
{
    validateRasterRows(grid);
    writeCellOrigins(origins);
    writeRasterDimensions(grid.columns, grid.rows, grid.localPrecision);
    for (const std::vector<ColorValue> &row : grid.rowCells)
        writeRasterRow(row.data(), row.size(), true);
    flushElement();
}

void ClearTextMetafileWriter::cellArray(Point<int> p, Point<int> q, Point<int> r, const ColorGrid &grid)
{
    writeFlatCellArray(cellOriginTokens(p, q, r), grid);
}

void ClearTextMetafileWriter::cellArrayReal(const RealVdcPoint &p, const RealVdcPoint &q,
    const RealVdcPoint &r, const ColorGrid &grid)
{
    writeFlatCellArray(cellOriginTokens(p, q, r), grid);
}

void ClearTextMetafileWriter::cellArrayRows(Point<int> p, Point<int> q, Point<int> r, const ColorRowGrid &grid)
{
    writeGroupedCellArray(cellOriginTokens(p, q, r), grid);
}

void ClearTextMetafileWriter::cellArrayRowsReal(const RealVdcPoint &p, const RealVdcPoint &q,
    const RealVdcPoint &r, const ColorRowGrid &grid)
{
    writeGroupedCellArray(cellOriginTokens(p, q, r), grid);
}

void ClearTextMetafileWriter::cellArray(Point<int> p, Point<int> q, Point<int> r,
    int colorPrecision, int nx, int ny, const int *colors)
{
    const std::optional<std::size_t> count = gridCellCount(nx, ny);
    if (!count || colors == nullptr || colorPrecision < 0)
        throw std::invalid_argument("Invalid cell array dimensions or data");
    ColorGrid grid{nx, ny, static_cast<std::uint32_t>(colorPrecision), {}};
    grid.cells.reserve(*count);
    for (std::size_t i = 0; i < *count; ++i)
        grid.cells.emplace_back(ColorIndex{checkedColorValue(colors[i])});
    cellArray(p, q, r, grid);
}

void ClearTextMetafileWriter::lineType(int value)
{
    startElement(5, (int) LType);

    writeSignedInt((int) value);

    flushElement();
}

void ClearTextMetafileWriter::writeStrokeIndexes(int id, int first, std::optional<int> second)
{
    if (first <= 0 || (second && *second <= 0))
        throw std::invalid_argument("Stroke indexes must be positive");
    startElement(5, id);
    writeSignedInt(first);
    if (second)
        writeSignedInt(*second);
    flushElement();
}

void ClearTextMetafileWriter::writeStrokeReal(int elementClass, int id, const RealOperand &value)
{
    if (!validStrokeReal(id, value))
        throw std::invalid_argument("Stroke real operand is out of range");
    const double *number = std::get_if<double>(&value);
    const std::string operand = number ? formatReal(*number) : " " + formatFixedPoint(std::get<FixedPointReal>(value));
    startElement(elementClass, id);
    writeString(operand);
    flushElement();
}

void ClearTextMetafileWriter::lineCap(int cap, int dashCap)
{
    writeStrokeIndexes(LCap, cap, dashCap);
}

void ClearTextMetafileWriter::lineJoin(int join)
{
    writeStrokeIndexes(LJoin, join);
}

void ClearTextMetafileWriter::lineTypeContinuation(int mode)
{
    writeStrokeIndexes(LTypeCont, mode);
}

void ClearTextMetafileWriter::edgeCap(int cap, int dashCap)
{
    writeStrokeIndexes(ECap, cap, dashCap);
}

void ClearTextMetafileWriter::edgeJoin(int join)
{
    writeStrokeIndexes(EJoin, join);
}

void ClearTextMetafileWriter::edgeTypeContinuation(int mode)
{
    writeStrokeIndexes(ETypeCont, mode);
}

void ClearTextMetafileWriter::lineTypeInitialOffset(const RealOperand &value)
{
    writeStrokeReal(5, LTypeOffset, value);
}

void ClearTextMetafileWriter::edgeTypeInitialOffset(const RealOperand &value)
{
    writeStrokeReal(5, ETypeOffset, value);
}

void ClearTextMetafileWriter::mitreLimit(const RealOperand &value)
{
    writeStrokeReal(3, MitreLimitId, value);
}

void ClearTextMetafileWriter::lineWidth(float value)
{
    writeSizeAttribute(LWidth, m_modes.lineWidth, value);
}

void ClearTextMetafileWriter::edgeWidth(float value)
{
    writeSizeAttribute(EdWidth, m_modes.edgeWidth, value);
}

void ClearTextMetafileWriter::writeUnsignedColorValue(std::uint32_t value)
{
    const std::string token = " " + std::to_string(value);
    writeString(token.c_str());
}

void ClearTextMetafileWriter::writeDirectColor(DirectColor color)
{
    writeUnsignedColorValue(color.red);
    writeUnsignedColorValue(color.green);
    writeUnsignedColorValue(color.blue);
    if (color.black)
        writeUnsignedColorValue(*color.black);
}

void ClearTextMetafileWriter::writeColorOperand(const ColorValue &color)
{
    if (const ColorIndex *index = std::get_if<ColorIndex>(&color))
        writeUnsignedColorValue(index->value);
    else
        writeDirectColor(std::get<DirectColor>(color));
}

void ClearTextMetafileWriter::writeColorAttribute(int elementCode, const ColorValue &color)
{
    validateColorOperand(color, std::holds_alternative<ColorIndex>(color) ? m_colorIndexLimit : m_colorComponentLimit);
    startElement(5, elementCode);
    writeColorOperand(color);
    flushElement();
}

std::string ClearTextMetafileWriter::formatSizeOperand(SpecificationMode mode, const BundleSize &size, bool allowNegative) const
{
    const bool absolute = mode == SpecificationMode::Absolute;
    return std::visit([this, absolute, allowNegative](auto value) -> std::string {
        using Value = decltype(value);
        if constexpr (std::is_same_v<Value, FixedPointReal>)
        {
            if (!allowNegative && value.whole < 0)
                throw std::out_of_range("Size must be nonnegative");
            if (absolute && m_vdcType == VdcType::Integer && value.fraction != 0)
                throw std::out_of_range("Absolute size requires an integer VDC operand");
            return " " + (absolute && m_vdcType == VdcType::Real
                ? formatVdcCoordinate(value) : formatFixedPoint(value));
        }
        else
        {
            if (!allowNegative && value < 0)
                throw std::out_of_range("Size must be nonnegative");
            if (absolute && m_vdcType == VdcType::Integer)
                return " " + std::to_string(integerVdcSize(value));
            if (absolute)
                return " " + formatVdcCoordinate(static_cast<double>(value));
            if constexpr (std::is_same_v<Value, int>)
                return " " + std::to_string(value);
            else
                return formatReal(value);
        }
    }, size);
}

void ClearTextMetafileWriter::hatchStyleDefinition(int index, HatchStyle style, const std::array<BundleSize, 4> &directions,
    const BundleSize &dutyCycle, const std::vector<int> &gaps, const std::vector<int> &lineTypes)
{
    validateHatchDefinition(index, style, gaps, lineTypes);
    if (gaps.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::out_of_range("Too many hatch lines");
    std::vector<std::string> encoded;
    for (const BundleSize &value : directions)
        encoded.push_back(formatSizeOperand(m_modes.interior, value, true));
    const std::string cycle = formatSizeOperand(m_modes.interior, dutyCycle);

    startElement(2, HatchStyleDef);
    writeSignedInt(index);
    writeString(style == HatchStyle::Parallel ? " Parallel" : " CrossHatch");
    for (const std::string &value : encoded)
        writeString(value);
    writeString(cycle);
    writeSignedInt(static_cast<int>(gaps.size()));
    for (int gap : gaps)
        writeSignedInt(gap);
    for (int type : lineTypes)
        writeSignedInt(type);
    flushElement();
}

void ClearTextMetafileWriter::geometricPatternDefinition(int index, int segment, const VdcPoint &first, const VdcPoint &second)
{
    if (index <= 0 || !distinctVdcPoints(first, second))
        throw std::invalid_argument("A geometric pattern requires a positive index and distinct corners");
    if (!m_segments.contains(segment) || m_segments.active == segment)
        throw std::logic_error("Geometric pattern refers to an undefined segment");
    const std::string firstPoint = formatVdcOperandPoint(first);
    const std::string secondPoint = formatVdcOperandPoint(second);

    startElement(2, GeoPatternDef);
    writeSignedInt(index);
    writeName(segment);
    writeString(firstPoint);
    writeString(secondPoint);
    flushElement();
}

void ClearTextMetafileWriter::lineAndEdgeTypeDefinition(int type, const BundleSize &repeatLength,
    const std::vector<int> &dashes)
{
    if (type >= 0 || dashes.empty())
        throw std::invalid_argument("A line type definition requires a negative index and at least one dash");
    for (int dash : dashes)
        if (dash < 0)
            throw std::invalid_argument("Dash length must be nonnegative");
    const std::string size = formatSizeOperand(m_modes.lineWidth, repeatLength);

    startElement(2, LineEdgeTypeDef);
    writeSignedInt(type);
    writeString(size);
    for (int dash : dashes)
        writeSignedInt(dash);
    flushElement();
}

void ClearTextMetafileWriter::writeBundleRepresentation(int elementCode, SpecificationMode mode, int bundleIndex,
    int type, const BundleSize &size, const ColorValue &color)
{
    if (bundleIndex <= 0 || type == 0)
        throw std::invalid_argument("A bundle index must be positive and its type must be nonzero");
    validateColorOperand(color, std::holds_alternative<ColorIndex>(color) ? m_colorIndexLimit : m_colorComponentLimit);
    const std::string sizeToken = formatSizeOperand(mode, size);
    startElement(2, elementCode);
    writeSignedInt(bundleIndex);
    writeSignedInt(type);
    writeString(sizeToken.c_str());
    writeColorOperand(color);
    flushElement();
}

void ClearTextMetafileWriter::lineColor(int value)
{
    lineColor(ColorIndex{checkedColorValue(value)});
}

void ClearTextMetafileWriter::lineColor(ColorValue color)
{
    writeColorAttribute(LColour, color);
}

void ClearTextMetafileWriter::markerType(int value)
{
    startElement(5, (int) MType);

    writeSignedInt(value);

    flushElement();
}

void ClearTextMetafileWriter::markerSize(float value)
{
    writeSizeAttribute(MSize, m_modes.markerSize, value);
}

void ClearTextMetafileWriter::markerColor(int value)
{
    markerColor(ColorIndex{checkedColorValue(value)});
}

void ClearTextMetafileWriter::markerColor(ColorValue color)
{
    writeColorAttribute(MColour, color);
}

void ClearTextMetafileWriter::textFontIndex(int value)
{
    startElement(5, (int) TFIndex);

    writeSignedInt(value);

    flushElement();
}

void ClearTextMetafileWriter::textPrecision(TextPrecision value)
{
    startElement(5, (int) TPrec);

    switch (static_cast<int>(value))
    {
    case string:
        writeString(" String");
        break;

    case character:
        writeString(" Character");
        break;

    case stroke:
        writeString(" Stroke");
        break;
    }

    flushElement();
}

void ClearTextMetafileWriter::charExpansion(float value)
{
    writeRealAttribute(CExpFac, value);
}

void ClearTextMetafileWriter::charSpacing(float value)
{
    writeRealAttribute(CSpace, value);
}

void ClearTextMetafileWriter::textColor(int index)
{
    textColor(ColorIndex{checkedColorValue(index)});
}

void ClearTextMetafileWriter::textColor(ColorValue color)
{
    writeColorAttribute(TColour, color);
}

void ClearTextMetafileWriter::charHeight(int value)
{
    requireVdcType(VdcType::Integer);
    if (value < 0)
        throw std::out_of_range("Character height must be nonnegative");
    startElement(5, CHeight);
    writeSignedInt(value);
    flushElement();
}

void ClearTextMetafileWriter::charHeightReal(const RealVdcCoordinate &value)
{
    requireVdcType(VdcType::Real);
    const double *real = std::get_if<double>(&value);
    if (real ? *real < 0 : std::get<FixedPointReal>(value).whole < 0)
        throw std::out_of_range("Character height must be nonnegative");

    const std::string token = " " + formatVdcCoordinate(value);
    startElement(5, CHeight);
    writeString(token.c_str());
    flushElement();
}

void ClearTextMetafileWriter::charOrientation(int upX, int upY, int baseX, int baseY)
{
    requireVdcType(VdcType::Integer);
    startElement(5, (int) COrient);

    writeSignedInt(upX);
    writeSignedInt(upY);
    writeSignedInt(baseX);
    writeSignedInt(baseY);

    flushElement();
}

void ClearTextMetafileWriter::charOrientationReal(const RealVdcPoint &up, const RealVdcPoint &base)
{
    const RealVdcPoint vectors[]{up, base};
    writeRealPoints(5, COrient, vectors, 2);
}

void ClearTextMetafileWriter::textPath(TextPath value)
{
    startElement(5, (int) TPath);

    switch (static_cast<int>(value))
    {
    case right:
        writeString(" Right");
        break;

    case left:
        writeString(" Left");
        break;

    case up:
        writeString(" Up");
        break;

    case down:
        writeString(" Down");
        break;
    }

    flushElement();
}

void ClearTextMetafileWriter::textAlignment(HorizAlign horiz, VertAlign vert, float contHoriz, float contVert)
{
    const std::string horizontal = formatReal(contHoriz);
    const std::string vertical = formatReal(contVert);

    startElement(5, (int) TAlign);

    switch (static_cast<int>(horiz))
    {
    case normal_h:
        writeString(" NormHoriz");
        break;

    case left_h:
        writeString(" Left");
        break;

    case center_h:
        writeString(" Ctr");
        break;

    case right_h:
        writeString(" Right");
        break;

    case cont_h:
        writeString(" ContHoriz");
        break;
    }

    switch (static_cast<int>(vert))
    {
    case normal_v:
        writeString(" NormVert");
        break;

    case top_v:
        writeString(" Top");
        break;

    case cap_v:
        writeString(" Cap");
        break;

    case half_v:
        writeString(" Half");
        break;

    case base_v:
        writeString(" Base");
        break;

    case bottom_v:
        writeString(" Bottom");
        break;

    case cont_v:
        writeString(" ContVert");
        break;
    }

    writeString(horizontal.c_str());
    writeString(vertical.c_str());

    flushElement();
}

void ClearTextMetafileWriter::aspectSourceFlags(const std::vector<AspectSourceFlag> &flags)
{
    validateAspectSourceFlags(flags);
    startElement(5, AspsFlags);
    for (const AspectSourceFlag &flag : flags)
    {
        appendBufferByte(' ');
        writeString(cgmt_attr[aspectAttributeIds[static_cast<std::size_t>(flag.aspect)]]);
        writeString(flag.source == AspectSource::Individual ? " Indiv" : " Bundled");
    }
    flushElement();
}

void ClearTextMetafileWriter::interiorStyleSpecificationMode(SpecificationMode mode)
{
    writeSizeMode(InteriorModeId, mode);
    m_modes.interior = mode;
}

void ClearTextMetafileWriter::interpolatedInterior(InterpolationStyle style, const std::vector<BundleSize> &geometry,
    const std::vector<RealOperand> &stages, const std::vector<ColorValue> &colors)
{
    const std::size_t geometrySize = interpolationGeometrySize(style);
    if (geometrySize == 0 || geometry.size() != geometrySize || !validInterpolationGeometry(geometry)
        || !validInterpolationStages(style, stages) || colors.size() != interpolationColorCount(style, stages.size()))
        throw std::invalid_argument("Invalid interpolated interior operands");
    for (const ColorValue &color : colors)
        validateColorOperand(color, m_modes.color == ColorMode::Indexed ? m_colorIndexLimit : m_colorComponentLimit);

    if (stages.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::out_of_range("Interpolation stage count exceeds integer range");
    std::vector<std::string> encodedGeometry;
    for (const BundleSize &item : geometry)
        encodedGeometry.push_back(formatSizeOperand(m_modes.interior, item, true));
    std::vector<std::string> encodedStages;
    for (const RealOperand &stage : stages)
    {
        const double *number = std::get_if<double>(&stage);
        encodedStages.push_back(number ? formatReal(*number) : " " + formatFixedPoint(std::get<FixedPointReal>(stage)));
    }
    startElement(5, InterpInterior);
    writeSignedInt(static_cast<int>(style));
    for (const std::string &value : encodedGeometry)
        writeString(value);
    writeSignedInt(static_cast<int>(stages.size()));
    for (const std::string &value : encodedStages)
        writeString(value);
    for (const ColorValue &color : colors)
        writeColorOperand(color);
    flushElement();
}

void ClearTextMetafileWriter::textScoreType(const std::vector<TextScoreFlag> &scores)
{
    if (scores.empty())
        throw std::invalid_argument("At least one text score is required");
    for (const TextScoreFlag &score : scores)
        if (score.type <= 0)
            throw std::out_of_range("Text score index is out of range");

    startElement(5, TextScore);
    for (const TextScoreFlag &score : scores)
    {
        writeSignedInt(score.type);
        writeString(score.enabled ? " On" : " Off");
    }
    flushElement();
}

void ClearTextMetafileWriter::restrictedTextType(int type)
{
    if (type <= 0)
        throw std::out_of_range("Restricted text type is out of range");
    startElement(5, RestrictedTextTypeId);
    writeSignedInt(type);
    flushElement();
}

void ClearTextMetafileWriter::interiorStyle(InteriorStyle value)
{
    const char *name = interiorStyleName(value, m_metafileVersion);
    startElement(5, IntStyle);
    writeString(name);
    flushElement();
}

void ClearTextMetafileWriter::fillColor(int value)
{
    fillColor(ColorIndex{checkedColorValue(value)});
}

void ClearTextMetafileWriter::fillColor(ColorValue color)
{
    writeColorAttribute(FillColour, color);
}

void ClearTextMetafileWriter::hatchIndex(int value)
{
    startElement(5, (int) HatchIndex);
    writeSignedInt(value);
    flushElement();
}

void ClearTextMetafileWriter::patternIndex(int value)
{
    startElement(5, (int) PatIndex);
    writeSignedInt(value);
    flushElement();
}

void ClearTextMetafileWriter::writeIndexAttribute(int elementCode, int value)
{
    startElement(5, elementCode);
    writeSignedInt(value);
    flushElement();
}

void ClearTextMetafileWriter::writeBundleIndex(int elementCode, int index)
{
    if (index <= 0)
        throw std::invalid_argument("A bundle index must be positive");
    writeIndexAttribute(elementCode, index);
}

void ClearTextMetafileWriter::lineBundleIndex(int index)
{
    writeBundleIndex(LBIndex, index);
}

void ClearTextMetafileWriter::markerBundleIndex(int index)
{
    writeBundleIndex(MBIndex, index);
}

void ClearTextMetafileWriter::textBundleIndex(int index)
{
    writeBundleIndex(TBIndex, index);
}

void ClearTextMetafileWriter::fillBundleIndex(int index)
{
    writeBundleIndex(FillBIndex, index);
}

void ClearTextMetafileWriter::edgeBundleIndex(int index)
{
    writeBundleIndex(EdBIndex, index);
}

void ClearTextMetafileWriter::edgeType(int value)
{
    if (value == 0)
        throw std::invalid_argument("An edge type must be nonzero");
    writeIndexAttribute(EType, value);
}

void ClearTextMetafileWriter::edgeColor(ColorValue color)
{
    writeColorAttribute(EdColour, color);
}

void ClearTextMetafileWriter::edgeVisibility(bool enabled)
{
    startElement(5, EdVis);
    writeString(enabled ? " On" : " Off");
    flushElement();
}

void ClearTextMetafileWriter::fillReferencePoint(Point<int> point)
{
    writeIntegerPoints(5, FillRef, &point, 1);
}

void ClearTextMetafileWriter::fillReferencePointReal(const RealVdcPoint &point)
{
    writeRealPoints(5, FillRef, &point, 1);
}

void ClearTextMetafileWriter::patternSize(Point<int> height, Point<int> width)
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

void ClearTextMetafileWriter::patternSizeReal(const RealVdcPoint &height, const RealVdcPoint &width)
{
    if (m_modes.interior != SpecificationMode::Absolute)
    {
        const auto encode = [this](const RealVdcCoordinate &coordinate) {
            return std::visit([this](auto value) { return formatSizeOperand(m_modes.interior, BundleSize{value}, true); }, coordinate);
        };
        const std::array<std::string, 4> values{encode(height.x), encode(height.y), encode(width.x), encode(width.y)};
        startElement(5, PatSize);
        for (const std::string &value : values)
            writeString(value);
        flushElement();
        return;
    }
    const RealVdcPoint vectors[] = {height, width};
    writeRealPoints(5, PatSize, vectors, std::size(vectors));
}

void ClearTextMetafileWriter::patternTable(int index, const ColorGrid &grid)
{
    if (index <= 0)
        throw std::invalid_argument("A pattern table index must be positive");
    validateRasterGrid(grid);

    startElement(5, PatTab);
    writeSignedInt(index);
    writeFlatRaster(grid);
}

void ClearTextMetafileWriter::colorTable(int startIndex, const std::vector<Color> &colors)
{
    colorTable(ColorIndex{checkedColorValue(startIndex)}, mapNormalizedColors(colors, m_colorComponentLimit));
}

void ClearTextMetafileWriter::colorTable(ColorIndex startIndex, const std::vector<DirectColor> &colors)
{
    validateColorTable(startIndex, colors.size(), m_colorIndexLimit);
    for (DirectColor color : colors)
        validateDirectColor(color, m_colorComponentLimit);

    startElement(5, ColTab);
    writeUnsignedColorValue(startIndex.value);
    for (DirectColor color : colors)
        writeDirectColor(color);
    flushElement();
}

}        // namespace cgm
