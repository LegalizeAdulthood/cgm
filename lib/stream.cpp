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

void MetafileStreamWriter::flushBuffer()
{
    if (m_useStream)
    {
        m_stream.write(m_output, m_outputIndex);
    }
    else
    {
        gks_write_file(m_fd, m_output, m_outputIndex);
    }
    m_outputIndex = 0;
    m_output[0] = 0;
}

}        // namespace cgm
