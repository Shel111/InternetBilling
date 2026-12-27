#pragma once
#include "domain.h"
#include <charconv>
#include <algorithm>
#include <format>
#include <stdexcept>
#include <string_view>

inline std::string trim(std::string_view s)
{
    auto first = s.find_first_not_of(" \t\r\n\f\v");
    if (first == s.npos)
        return {};
    return std::string(s.substr(first, s.find_last_not_of(" \t\r\n\f\v") - first + 1));
}

inline std::string iso(Date date)
{
    if (!date.ok() || int(date.year()) < 1 || int(date.year()) > 9999)
        throw std::invalid_argument("Недопустимая дата.");
    return std::format("{:%F}", date);
}

inline Date readDate(std::string_view value)
{
    if (value.size() != 10 || value[4] != '-' || value[7] != '-')
        return {};
    auto number = [&](size_t pos, size_t length)
    {
        unsigned n{};
        auto end = value.data() + pos + length;
        auto [p, ec] = std::from_chars(value.data() + pos, end, n);
        return (p == end && ec == std::errc{}) ? n : 0u;
    };
    using namespace std::chrono;
    auto d = year(int(number(0, 4))) / number(5, 2) / number(8, 2);
    return d.ok() && int(d.year()) > 0 ? d : Date{};
}

// При делении не берём модуль всего числа: минимальный int64_t не имеет положительной пары.
inline std::string decimal(std::int64_t n, char separator = '.')
{
    auto whole = n / 100, tail = n % 100;
    return std::format("{}{}{}{:02}", n < 0 ? "-" : "", whole < 0 ? -whole : whole, separator,
                       tail < 0 ? -tail : tail);
}
