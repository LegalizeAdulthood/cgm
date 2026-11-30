#pragma once

#include <cgm/cgm.h>

#include "impl.h"

#include <array>
#include <iosfwd>
#include <sstream>

namespace cgm
{
class MetafileStreamWriter : public MetafileWriter
{
public:
    explicit MetafileStreamWriter(std::ostream &stream);
    explicit MetafileStreamWriter(int fd);

protected:
    virtual void flushBuffer();
    void checkOutput() const;
    void prepareElement(int elementClass, int elementId);
    void recordElement();
    void checkPictureElement(int elementClass, int elementId) const;
    void resetMetafileDefaults();
    std::string captureDefaults(const std::function<void(MetafileWriter &)> &write);
    void resetPictureModes();
    static std::uint32_t checkedColorValue(int value);
    void validateColorMode(const ColorValue &value) const;
    void validateColorOperand(const ColorValue &color, std::uint32_t limit) const;
    void validateColorIndex(ColorIndex index, std::uint32_t precisionLimit) const;
    void validateColorTable(ColorIndex startIndex, std::size_t count, std::uint32_t precisionLimit) const;
    void validateDirectColor(DirectColor color, std::uint32_t precisionLimit) const;
    void validateColorModel(ColorModel model) const;
    std::size_t m_symbolLibraryCount = 0;
    std::size_t m_fontCount = 0;
    std::size_t m_characterSetCount = 0;
    std::set<std::int64_t> m_glyphIndices;
    ColorModel m_colorModel = ColorModel::RGB;
    bool m_hasColorModel = false;
    bool m_hasColorExtent = false;
    void setColorExtent(DirectColor minimum, DirectColor maximum);
    void validateSizeMode(SpecificationMode mode) const;
    void requireVdcType(VdcType type) const;
    void requireViewportReal(bool real) const;
    int validateElementList(const std::vector<MetafileElementEntry> &entries) const;
    void validateMetafileVersion(int version) const;
    static int integerVdcSize(double value);

    std::vector<DirectColor> mapNormalizedColors(
        const std::vector<Color> &colors, std::uint64_t componentLimit) const;

    std::array<std::uint32_t, 3> m_colorMinimum{0, 0, 0};
    std::array<std::uint32_t, 3> m_colorMaximum{255, 255, 255};
    struct PictureModes
    {
        SpecificationMode lineWidth = SpecificationMode::Scaled;
        SpecificationMode markerSize = SpecificationMode::Scaled;
        SpecificationMode edgeWidth = SpecificationMode::Scaled;
        SpecificationMode interior = SpecificationMode::Absolute;
        ColorMode color = ColorMode::Indexed;
        DeviceViewportMode viewport = DeviceViewportMode::Fraction;
    };
    PictureModes m_modes;
    PictureModes m_defaultModes;
    std::optional<std::uint32_t> m_maximumColorIndex;
    VdcType m_vdcType = VdcType::Integer;

    std::ostream &m_stream;
    std::ostringstream m_buffer;
    int m_fd;
    bool m_useStream;
    bool m_outputFailed = false;
    std::string *m_defaultsOutput = nullptr;
    enum class PictureState
    {
        Outside,
        Descriptor,
        Body
    };
    PictureState m_pictureState = PictureState::Outside;
    void validateSegmentAttribute(int id, int name) const;
    void validateSegmentName(int name) const;
    void recordSegmentDefinition(int name);
    void validateCopiedSegment(int name) const;
    SegmentState m_segments;
    std::set<int> m_pictureContexts;
    std::set<int> m_segmentContexts;
    std::set<int> &contextNames();
    ApplicationScopes m_applications;
    ApplicationContexts<PictureModes> m_applicationModes;
    std::optional<TileArrayDefinition> m_tileArray;
    std::uint64_t m_tilesRemaining = 0;
    PrimitiveScope m_primitiveScope = PrimitiveScope::None;
    bool m_textOpen = false;
    bool m_metafileOpen = false;
    bool m_explicitMetafileWritten = false;
    bool m_hasPictures = false;
    int m_metafileVersion = 1;
    int m_requiredMetafileVersion = 1;
    bool m_hasVersion = false;
    bool m_hasElementList = false;
    int m_elementClass = 0;
    int m_elementId = 0;
    int m_outputIndex{};             /* output buffer index */
    char m_output[max_buffer + 2]{}; /* output buffer */
};

}        // namespace cgm
