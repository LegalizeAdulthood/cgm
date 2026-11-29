#pragma once

#include <charconv>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace cgm::detail
{

inline std::optional<std::int64_t> clearInteger(std::optional<std::string_view> input)
{
    if (!input)
        return std::nullopt;
    std::string_view text = *input;
    if (text.empty())
        throw std::invalid_argument("Missing clear-text integer digits");
    const bool negative = text.front() == '-';
    if (negative || text.front() == '+')
        text.remove_prefix(1);

    int base = 10;
    const std::size_t marker = text.find('#');
    if (marker != std::string_view::npos)
    {
        const char *const end = text.data() + marker;
        const std::from_chars_result result = std::from_chars(text.data(), end, base);
        if (result.ec != std::errc{} || result.ptr != end || base < 2 || base > 16
            || text.front() == '0')
            throw std::invalid_argument("Invalid clear-text integer base");
        text.remove_prefix(marker + 1);
    }

    std::uint64_t magnitude = 0;
    const char *const end = text.data() + text.size();
    const std::from_chars_result result = std::from_chars(text.data(), end, magnitude, base);
    const std::uint64_t maximum = std::numeric_limits<std::int64_t>::max();
    if (result.ec != std::errc{} || result.ptr != end || magnitude > maximum + negative)
        throw std::invalid_argument("Invalid or out-of-range clear-text integer");
    if (magnitude > maximum)
        return std::numeric_limits<std::int64_t>::min();
    const std::int64_t value = static_cast<std::int64_t>(magnitude);
    return negative ? -value : value;
}

inline double clearReal(std::string_view text)
{
    if (text.empty())
        throw std::invalid_argument("Missing clear-text real digits");
    if (text.front() == '+')
    {
        text.remove_prefix(1);
        if (text.empty() || text.front() == '-')
            throw std::invalid_argument("Invalid clear-text real sign");
    }

    double value;
    const char *const end = text.data() + text.size();
    const std::from_chars_result result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value))
        throw std::invalid_argument("Invalid or out-of-range clear-text real");
    return value;
}

}
