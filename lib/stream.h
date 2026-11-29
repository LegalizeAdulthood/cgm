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
    void resetSizeModes();
    void validateSizeMode(SpecificationMode mode) const;
    void requireVdcType(VdcType type) const;
    int validateElementList(const std::vector<MetafileElementEntry> &entries) const;
    void validateElementListVersion(int version) const;
    static int integerVdcSize(double value);

    std::vector<std::array<std::uint32_t, 3>> mapNormalizedColors(
        const std::vector<Color> &colors, std::uint64_t componentLimit) const;

    std::array<int, 3> m_colorMinimum{0, 0, 0};
    std::array<int, 3> m_colorMaximum{255, 255, 255};
    VdcType m_vdcType = VdcType::Integer;
    SpecificationMode m_lineWidthMode = SpecificationMode::Scaled;
    SpecificationMode m_markerSizeMode = SpecificationMode::Scaled;
    SpecificationMode m_edgeWidthMode = SpecificationMode::Scaled;

    std::ostream &m_stream;
    std::ostringstream m_buffer;
    int m_fd;
    bool m_useStream;
    bool m_outputFailed = false;
    enum class PictureState
    {
        Outside,
        Descriptor,
        Body
    };
    PictureState m_pictureState = PictureState::Outside;
    bool m_metafileOpen = false;
    bool m_explicitMetafileWritten = false;
    bool m_hasPictures = false;
    int m_metafileVersion = 1;
    int m_requiredElementListVersion = 1;
    bool m_hasVersion = false;
    bool m_hasElementList = false;
    int m_elementClass = 0;
    int m_elementId = 0;
    int m_outputIndex{};             /* output buffer index */
    char m_output[max_buffer + 2]{}; /* output buffer */
};

}        // namespace cgm
