#pragma once

#include <cgm/cgm.h>

#include <algorithm>
#include <limits>
#include <optional>
#include <stdexcept>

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

inline std::uint64_t rasterByteCount(std::uint64_t bits)
{
    return bits / 8 + (bits % 8 != 0);
}

inline std::uint32_t rasterLimit(int width)
{
    return static_cast<std::uint32_t>((std::uint64_t{1} << width) - 1);
}

class RasterBitReader
{
public:
    RasterBitReader(const std::vector<std::uint8_t> &data, std::size_t position)
        : m_data(data), m_position(position) {}

    std::uint32_t read(int width)
    {
        std::uint32_t value = 0;
        while (width != 0)
        {
            if (m_position == m_data.size())
                throw std::out_of_range("Incomplete binary raster row");
            const int bits = std::min(width, m_remaining);
            width -= bits;
            m_remaining -= bits;
            value = (value << bits) | ((m_data[m_position] >> m_remaining) & rasterLimit(bits));
            if (m_remaining == 0)
            {
                m_remaining = 8;
                ++m_position;
            }
        }
        return value;
    }

    ColorValue readColor(int width, ColorMode mode, std::uint32_t maximumIndex, ColorModel model)
    {
        if (mode == ColorMode::Direct)
        {
            DirectColor color{read(width), read(width), read(width)};
            if (model == ColorModel::CMYK)
                color.black = read(width);
            return color;
        }
        const std::uint32_t index = read(width);
        if (index > maximumIndex)
            throw std::out_of_range("Raster colour index exceeds the declared maximum");
        return ColorIndex{index};
    }

    void align(bool required)
    {
        if (m_remaining != 8)
        {
            ++m_position;
            m_remaining = 8;
        }
        if (m_position % 2 != 0 && (required || m_position < m_data.size()))
        {
            if (m_position == m_data.size() || m_data[m_position++] != 0)
                throw std::out_of_range("Invalid binary raster alignment octet");
        }
    }

    std::size_t position() const { return m_position; }
    bool atEnd() const { return m_position == m_data.size(); }

private:
    const std::vector<std::uint8_t> &m_data;
    std::size_t m_position;
    int m_remaining = 8;
};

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
            if (direct.black)
                write(*direct.black, width);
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
