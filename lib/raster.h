#pragma once

#include <cgm/cgm.h>

#include <algorithm>
#include <limits>
#include <optional>

namespace cgm
{
inline std::optional<std::size_t> gridCellCount(std::int64_t columns, std::int64_t rows)
{
    if (columns <= 0 || rows <= 0 || columns > std::numeric_limits<int>::max()
        || rows > std::numeric_limits<int>::max()
        || static_cast<std::size_t>(columns) > std::numeric_limits<std::size_t>::max() / rows)
        return std::nullopt;
    return static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows);
}

inline bool isRasterWidth(std::uint32_t width)
{
    return width == 1 || width == 2 || width == 4 || width == 8
        || width == 16 || width == 24 || width == 32;
}

inline std::uint32_t rasterLimit(int width)
{
    return static_cast<std::uint32_t>((std::uint64_t{1} << width) - 1);
}

template <typename Emit>
class RasterBitWriter
{
public:
    explicit RasterBitWriter(Emit emit) : m_emit(emit) {}

    void write(std::uint32_t value, int width)
    {
        while (width != 0)
        {
            const int bits = std::min(width, m_space);
            width -= bits;
            m_space -= bits;
            m_octet |= ((value >> width) & rasterLimit(bits)) << m_space;
            if (m_space == 0)
                emitOctet();
        }
    }

    void writeColor(const ColorValue &color, int width)
    {
        if (const ColorIndex *index = std::get_if<ColorIndex>(&color))
            write(index->value, width);
        else
        {
            const DirectColor &direct = std::get<DirectColor>(color);
            write(direct.red, width);
            write(direct.green, width);
            write(direct.blue, width);
        }
    }

    void finishRow(bool aligned)
    {
        if (m_space != 8)
            emitOctet();
        if (aligned && m_odd)
            m_emit(0);
        m_odd = false;
    }

private:
    void emitOctet()
    {
        m_emit(m_octet);
        m_octet = 0;
        m_space = 8;
        m_odd = !m_odd;
    }

    Emit m_emit;
    int m_space = 8;
    unsigned int m_octet = 0;
    bool m_odd = false;
};
}
