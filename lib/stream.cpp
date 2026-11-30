#include "stream.h"

#include "gkscore.h"
#include "impl.h"

#include <algorithm>
#include <iostream>
#include <cstdlib>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace cgm
{
MetafileStreamWriter::MetafileStreamWriter(std::ostream &stream)
    : m_stream(stream),
    m_fd{},
    m_useStream(true)
{
}

MetafileStreamWriter::MetafileStreamWriter(int fd)
    : m_stream(m_buffer),
    m_fd(fd),
    m_useStream(false)
{
}

void MetafileStreamWriter::resetMetafileDefaults()
{
    m_symbolLibraryCount = 0;
    m_fontCount = 0;
    m_characterSetCount = 0;
    m_glyphIndices.clear();
    m_colorModel = ColorModel::RGB;
    m_hasColorModel = false;
    m_hasColorExtent = false;
    m_colorMinimum = {0, 0, 0};
    m_colorMaximum = {255, 255, 255};
    m_maximumColorIndex = defaultMaximumColorIndex;
    m_vdcType = VdcType::Integer;
    m_defaultModes = {};
    resetPictureModes();
}

void MetafileStreamWriter::resetPictureModes()
{
    m_modes = m_defaultModes;
}

std::uint32_t MetafileStreamWriter::checkedColorValue(int value)
{
    if (value < 0)
        throw std::out_of_range("Colour operands must be nonnegative");
    return static_cast<std::uint32_t>(value);
}

void MetafileStreamWriter::validateColorMode(const ColorValue &value) const
{
    if (std::holds_alternative<ColorIndex>(value) != (m_modes.color == ColorMode::Indexed))
        throw std::invalid_argument("Colour operand conflicts with the selection mode");
}

void MetafileStreamWriter::validateColorOperand(const ColorValue &color, std::uint32_t limit) const
{
    validateColorMode(color);
    if (const ColorIndex *index = std::get_if<ColorIndex>(&color))
        validateColorIndex(*index, limit);
    else
        validateDirectColor(std::get<DirectColor>(color), limit);
}

void MetafileStreamWriter::validateColorIndex(ColorIndex index, std::uint32_t precisionLimit) const
{
    if (index.value > precisionLimit || (m_maximumColorIndex && index.value > *m_maximumColorIndex))
        throw std::out_of_range("Colour index exceeds the active limit");
}

void MetafileStreamWriter::validateColorTable(ColorIndex startIndex, std::size_t count,
    std::uint32_t precisionLimit) const
{
    if (count == 0)
        throw std::invalid_argument("A colour table requires at least one entry");
    validateColorIndex(startIndex, precisionLimit);
    const std::uint32_t limit = std::min(precisionLimit, m_maximumColorIndex.value_or(precisionLimit));
    if (count - 1 > limit - startIndex.value)
        throw std::out_of_range("Colour table ends outside the active index range");
}

void MetafileStreamWriter::validateColorModel(ColorModel model) const
{
    const int ordinal = static_cast<int>(model);
    if (ordinal < 1 || ordinal > 5)
        throw std::invalid_argument("Unsupported colour model");
    if (m_hasColorModel || m_hasColorExtent)
        throw std::logic_error("Specify COLOUR MODEL once before COLOUR VALUE EXTENT");
}

void MetafileStreamWriter::validateDirectColor(DirectColor color, std::uint32_t precisionLimit) const
{
    if (color.black.has_value() != (m_colorModel == ColorModel::CMYK))
        throw std::invalid_argument("Direct colour component count does not match the colour model");
    if (color.red > precisionLimit || color.green > precisionLimit || color.blue > precisionLimit
        || (color.black && *color.black > precisionLimit))
        throw std::out_of_range("Colour component exceeds the active precision");
}

void MetafileStreamWriter::setColorExtent(DirectColor minimum, DirectColor maximum)
{
    m_colorMinimum = {minimum.red, minimum.green, minimum.blue};
    m_colorMaximum = {maximum.red, maximum.green, maximum.blue};
}

void MetafileStreamWriter::validateSizeMode(SpecificationMode mode) const
{
    if (!supportsSizeSpecificationMode(mode, m_metafileVersion))
        throw std::invalid_argument("Size specification mode is invalid for this metafile version");
}

void MetafileStreamWriter::requireVdcType(VdcType type) const
{
    if (m_vdcType != type)
        throw std::logic_error("Coordinate type conflicts with VDC TYPE");
}

void MetafileStreamWriter::requireViewportReal(bool real) const
{
    if (real != (m_modes.viewport == DeviceViewportMode::Fraction))
        throw std::logic_error("Coordinate type conflicts with DEVICE VIEWPORT SPECIFICATION MODE");
}

int MetafileStreamWriter::integerVdcSize(double value)
{
    if (!(value >= std::numeric_limits<int>::min() && value <= std::numeric_limits<int>::max())
        || std::trunc(value) != value)
    {
        throw std::out_of_range("Absolute size requires an integer VDC operand");
    }
    return static_cast<int>(value);
}

std::vector<DirectColor> MetafileStreamWriter::mapNormalizedColors(
    const std::vector<Color> &colors, std::uint64_t componentLimit) const
{
    for (std::size_t i = 0; i < m_colorMinimum.size(); ++i)
    {
        if (m_colorMaximum[i] < m_colorMinimum[i]
            || static_cast<std::uint64_t>(m_colorMaximum[i]) > componentLimit)
        {
            throw std::out_of_range("Colour extent exceeds its component precision");
        }
    }

    std::vector<DirectColor> mapped;
    mapped.reserve(colors.size());
    for (Color color : colors)
    {
        const float channels[]{color.red, color.green, color.blue};
        std::array<std::uint32_t, 3> components{};
        for (std::size_t i = 0; i < components.size(); ++i)
        {
            if (!(channels[i] >= 0.0f && channels[i] <= 1.0f))
            {
                throw std::out_of_range("Normalized colour components must lie between zero and one");
            }
            const double extent = m_colorMaximum[i] - m_colorMinimum[i];
            components[i] = static_cast<std::uint32_t>(m_colorMinimum[i] + extent * channels[i]);
        }
        mapped.push_back({components[0], components[1], components[2]});
    }
    return mapped;
}

int MetafileStreamWriter::validateElementList(const std::vector<MetafileElementEntry> &entries) const
{
    const int required = minimumElementListVersion(entries);
    if (required == 0)
        throw std::invalid_argument("Unknown CGM element list entry");
    if ((m_hasVersion || !m_metafileOpen) && m_metafileVersion < required)
        throw std::invalid_argument("Element list requires a later CGM metafile version");
    return required;
}

void MetafileStreamWriter::validateMetafileVersion(int version) const
{
    if (m_requiredMetafileVersion > 1 && version < m_requiredMetafileVersion)
        throw std::invalid_argument("Metafile descriptors require a later CGM version");
}

std::string MetafileStreamWriter::captureDefaults(const std::function<void(MetafileWriter &)> &write)
{
    checkOutput();
    if (m_defaultsOutput || !m_metafileOpen || m_hasPictures || m_segments.active)
        throw std::logic_error("Metafile defaults require the metafile descriptor");

    const PictureModes previous = m_modes;
    const int previousRequiredVersion = m_requiredMetafileVersion;
    std::string payload;
    m_defaultsOutput = &payload;
    resetPictureModes();
    try
    {
        write(*this);
        flushBuffer();
        if (payload.empty())
            throw std::invalid_argument("A metafile defaults scope requires at least one element");
    }
    catch (...)
    {
        m_defaultsOutput = nullptr;
        m_outputIndex = 0;
        m_modes = previous;
        m_requiredMetafileVersion = previousRequiredVersion;
        throw;
    }
    m_defaultsOutput = nullptr;
    m_defaultModes = m_modes;
    return payload;
}

std::set<int> &MetafileStreamWriter::contextNames()
{
    return m_segments.active ? m_segmentContexts : m_pictureContexts;
}

void MetafileStreamWriter::validateSegmentAttribute(int id, int name) const
{
    if (!m_segments.allowsAttribute(id, name))
        throw std::logic_error("Segment attribute must define the open segment before its contents");
}

void MetafileStreamWriter::validateSegmentName(int name) const
{
    if (m_segments.contains(name))
        throw std::invalid_argument("Duplicate segment name");
}

void MetafileStreamWriter::recordSegmentDefinition(int name)
{
    const SegmentScope scope = m_pictureState == PictureState::Body ? SegmentScope::PictureBody
        : m_pictureState == PictureState::Descriptor ? SegmentScope::PictureDescriptor : SegmentScope::MetafileDescriptor;
    m_segments.begin(name, scope);
}

void MetafileStreamWriter::validateCopiedSegment(int name) const
{
    if (!m_segments.contains(name) || m_segments.active == name)
        throw std::invalid_argument("COPY SEGMENT requires an existing, closed segment");
    if (m_applications.hasContextIndependentFrame() && m_segments.definedInPictureBody(name))
        throw std::invalid_argument("COPY SEGMENT in a context-independent application structure requires a descriptor segment");
}

void MetafileStreamWriter::prepareElement(int elementClass, int elementId)
{
    checkOutput();
    const int scopeVersion = scopeElementVersion(elementClass, elementId);
    if (scopeVersion > 1 && m_metafileVersion < scopeVersion
        && (m_hasVersion || !m_metafileOpen || (elementClass != 1 && !m_defaultsOutput)))
        throw std::logic_error("Element requires a later metafile version");
    if (elementClass == 0 && elementId == B_TileArray && (m_pictureState != PictureState::Body || m_segments.active))
        throw std::logic_error("A tile array requires a picture body outside segments");
    if (elementClass == 0 && elementId == E_TileArray && m_tilesRemaining != 0)
        throw std::logic_error("Tile array is missing tiles");
    if (isTileElement(elementClass, elementId) && m_tilesRemaining == 0)
        throw std::logic_error("Tile exceeds the array's declared count");
    if (!m_applications.allows(elementClass, elementId, m_pictureState == PictureState::Body,
        m_segments.active.has_value(), m_primitiveScope != PrimitiveScope::None, m_textOpen))
        throw std::logic_error("Element is out of place in an application structure");
    if (!allowsPrimitiveScope(m_primitiveScope, elementClass, elementId))
        throw std::logic_error("Element is illegal in the current primitive scope");
    if (elementClass == 0 && isPrimitiveScopeDelimiter(elementId) && m_pictureState != PictureState::Body && !m_segments.active)
        throw std::logic_error("A primitive scope requires a picture body or open segment");
    if (elementClass == 0 && elementId == B_Seg
        && (!m_metafileOpen || m_segments.active
            || (m_pictureState == PictureState::Outside && m_hasPictures)
            || (m_pictureState == PictureState::Descriptor && m_metafileVersion < 3)))
        throw std::logic_error("BEGIN SEGMENT is illegal in the current state");
    if (elementClass == 8 && !m_defaultsOutput && m_pictureState != PictureState::Body && !m_segments.active)
        throw std::logic_error("Segment element requires a picture body or open segment");
    if (elementClass == 3 && (elementId == SavePrimCtx || elementId == RestorePrimCtx)
        && !m_segments.active && m_pictureState != PictureState::Body)
        throw std::logic_error("Primitive context requires a picture body or segment");
    if (elementClass == 0 && elementId == E_Seg && !m_segments.active)
        throw std::logic_error("END SEGMENT requires an open segment");
    if (elementClass == 2 && isVersionTwoPictureDescriptor(elementId) && (m_hasVersion || !m_metafileOpen) && m_metafileVersion < 2)
        throw std::logic_error("Picture descriptor requires metafile version 2 or later");
    if (elementClass == 4 && elementId == Circ_C_Reversed && m_metafileVersion < 2)
        throw std::logic_error("CIRCULAR ARC CENTRE REVERSED requires metafile version 2 or later");
    if (elementClass == 4 && elementId == App_Text && !m_textOpen)
        throw std::logic_error("APPEND TEXT requires an open text run");
    if (m_textOpen && !allowsTextContinuation(elementClass, elementId)
        && !isApplicationElement(elementClass, elementId))
        throw std::logic_error("Element is illegal before the final APPEND TEXT");
    if (m_defaultsOutput)
    {
        if (!isMetafileDefaultElement(elementClass, elementId))
            throw std::logic_error("Element is illegal in metafile defaults");
        m_elementClass = elementClass;
        m_elementId = elementId;
        return;
    }
    if (!m_metafileOpen && m_explicitMetafileWritten && (elementClass != 0 || elementId != B_Mf))
        throw std::logic_error("Begin a new CGM metafile before writing another element");
    if (m_metafileOpen)
    {
        if (elementClass == 0 && elementId == B_Mf)
            throw std::logic_error("A CGM metafile is already open");
        if (elementClass == 0 && elementId == E_Mf && (!m_hasVersion || !m_hasElementList))
            throw std::logic_error("CGM metafile requires METAFILE VERSION and METAFILE ELEMENT LIST");
        if (elementClass == 1 && ((elementId == MfVersion && m_hasVersion)
            || (elementId == MfElList && m_hasElementList)))
        {
            throw std::logic_error("Mandatory CGM metafile descriptor has already been written");
        }
        checkPictureElement(elementClass, elementId);
    }

    m_elementClass = elementClass;
    m_elementId = elementId;
}

void MetafileStreamWriter::checkPictureElement(int elementClass, int elementId) const
{
    if (m_segments.active)
    {
        const bool delimiter = elementClass == 0 && (elementId == E_Seg || isPrimitiveScopeDelimiter(elementId) || elementId == No_Op);
        const bool mode = elementClass == 2 && (elementId == ColSelMode || isSizeSpecificationModeElement(elementId));
        if (!delimiter && !mode && elementClass < 3)
            throw std::logic_error("Element is illegal inside a segment");
        return;
    }
    if (elementClass == 0)
    {
        switch (elementId)
        {
        case B_Pic:
            if (m_pictureState != PictureState::Outside || !m_hasVersion || !m_hasElementList)
                throw std::logic_error("BEGIN PICTURE requires a complete metafile descriptor and no open picture");
            break;
        case B_Pic_Body:
            if (m_pictureState != PictureState::Descriptor)
                throw std::logic_error("BEGIN PICTURE BODY requires an open picture descriptor");
            break;
        case E_Pic:
            if (m_pictureState != PictureState::Body)
                throw std::logic_error("END PICTURE requires a picture body");
            break;
        case E_Mf:
            if (m_pictureState != PictureState::Outside)
                throw std::logic_error("End the picture before ending the metafile");
            break;
        }
        return;
    }
    if (elementClass == 1 && m_hasPictures)
        throw std::logic_error("Metafile descriptor elements precede the first picture");
    if (elementClass == 2 && m_pictureState != PictureState::Descriptor)
    {
        const bool bodyMode = m_pictureState == PictureState::Body && m_metafileVersion >= 2
            && (elementId == ColSelMode || isSizeSpecificationModeElement(elementId));
        if (!bodyMode)
            throw std::logic_error("Picture descriptor element is out of place");
    }
    if (elementClass == 3 && elementId == TranspCellColor && m_pictureState == PictureState::Descriptor)
        return;
    if (elementClass >= 3 && elementClass <= 5 && m_pictureState != PictureState::Body)
        throw std::logic_error("CGM element requires a picture body");
}

void MetafileStreamWriter::recordElement()
{
    if (m_elementClass == 1 && m_elementId == CVExtent)
        m_hasColorExtent = true;
    if (isTileElement(m_elementClass, m_elementId))
        --m_tilesRemaining;
    if (m_elementClass == 0 && m_elementId == E_TileArray)
        m_tileArray.reset();
    m_primitiveScope = nextPrimitiveScope(m_primitiveScope, m_elementClass, m_elementId);
    m_applications.advance(m_elementClass, m_elementId);
    m_segments.advance(m_elementClass, m_elementId);
    if (m_elementClass == 1 || m_defaultsOutput)
        m_requiredMetafileVersion = std::max(m_requiredMetafileVersion, scopeElementVersion(m_elementClass, m_elementId));
    if (m_elementClass == 0 && m_elementId == B_Seg)
        m_segmentContexts.clear();
    if (m_elementClass == 0 && m_elementId == E_Seg)
    {
        if (m_pictureState == PictureState::Outside)
            m_defaultModes = m_modes;
        m_segments.active.reset();
    }
    if (m_elementClass == 2 && isVersionTwoPictureDescriptor(m_elementId))
        m_requiredMetafileVersion = std::max(2, m_requiredMetafileVersion);
    if (m_elementClass == 0 && m_elementId == B_Mf)
    {
        m_metafileOpen = true;
        m_explicitMetafileWritten = true;
        m_metafileVersion = 1;
        m_requiredMetafileVersion = 1;
        m_hasPictures = false;
        m_applications = {};
        m_applicationModes = {};
        m_segments = {};
        m_pictureContexts.clear();
        m_segmentContexts.clear();
        m_pictureState = PictureState::Outside;
        m_hasVersion = false;
        m_hasElementList = false;
    }
    if (m_elementClass == 0 && m_elementId == E_Mf)
        m_metafileOpen = false;
    if (m_metafileOpen && m_elementClass == 0)
    {
        switch (m_elementId)
        {
        case B_Pic:
            m_pictureState = PictureState::Descriptor;
            m_hasPictures = true;
            m_applications.nextPicture();
            m_segments.localNames.clear();
            m_pictureContexts.clear();
            break;
        case B_Pic_Body:
            m_pictureState = PictureState::Body;
            m_applicationModes.startPicture(m_modes);
            break;
        case E_Pic: m_pictureState = PictureState::Outside; break;
        }
    }
    if (m_metafileOpen && m_elementClass == 1)
    {
        if (m_elementId == MfVersion)
            m_hasVersion = true;
        if (m_elementId == MfElList)
            m_hasElementList = true;
    }
}

void MetafileStreamWriter::checkOutput() const
{
    if (m_outputFailed)
    {
        throw std::ios_base::failure("CGM writer stopped after an output failure");
    }
}

void MetafileStreamWriter::flushBuffer()
{
    checkOutput();
    if (m_outputIndex == 0)
        return;

    if (m_defaultsOutput)
    {
        m_defaultsOutput->append(m_output, static_cast<std::size_t>(m_outputIndex));
        m_outputIndex = 0;
        return;
    }
    m_outputFailed = true;
    if (m_useStream)
    {
        m_stream.write(m_output, m_outputIndex);
        if (!m_stream)
        {
            throw std::ios_base::failure("Failed to write CGM stream");
        }
    }
    else if (gks_write_file(m_fd, m_output, m_outputIndex) != m_outputIndex)
    {
        throw std::ios_base::failure("Failed to write CGM file descriptor");
    }
    m_outputIndex = 0;
    m_outputFailed = false;
}

}        // namespace cgm
