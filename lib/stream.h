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
    void resetSizeModes();
    static int integerVdcSize(double value);

    std::vector<std::array<std::uint32_t, 3>> mapNormalizedColors(
        const std::vector<Color> &colors, std::uint64_t componentLimit) const;

    std::array<int, 3> m_colorMinimum{0, 0, 0};
    std::array<int, 3> m_colorMaximum{255, 255, 255};
    VdcType m_vdcType = VdcType::Integer;
    SpecificationMode m_lineWidthMode = SpecificationMode::Scaled;
    SpecificationMode m_markerSizeMode = SpecificationMode::Scaled;

    std::ostream &m_stream;
    std::ostringstream m_buffer;
    int m_fd;
    bool m_useStream;
    bool m_outputFailed = false;
    int m_outputIndex{};             /* output buffer index */
    char m_output[max_buffer + 2]{}; /* output buffer */
};

}        // namespace cgm
