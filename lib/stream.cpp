#include "stream.h"

#include "gkscore.h"
#include "impl.h"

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

void MetafileStreamWriter::resetSizeModes()
{
    m_lineWidthMode = SpecificationMode::Scaled;
    m_markerSizeMode = SpecificationMode::Scaled;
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

std::vector<std::array<std::uint32_t, 3>> MetafileStreamWriter::mapNormalizedColors(
    const std::vector<Color> &colors, std::uint64_t componentLimit) const
{
    for (std::size_t i = 0; i < m_colorMinimum.size(); ++i)
    {
        if (m_colorMinimum[i] < 0 || m_colorMaximum[i] < m_colorMinimum[i]
            || static_cast<std::uint64_t>(m_colorMaximum[i]) > componentLimit)
        {
            throw std::out_of_range("Colour extent exceeds its component precision");
        }
    }

    std::vector<std::array<std::uint32_t, 3>> mapped;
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
        mapped.push_back(components);
    }
    return mapped;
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
