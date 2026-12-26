#pragma once

#include <cstdint>
#include <cstdio>
#include <string>

namespace realdeath {

inline std::string fixed(double number, int digits)
{
    char text[48];
    std::snprintf(text, sizeof(text), "%.*f", digits, number);
    return text;
}

inline std::string seconds(std::uint64_t time)
{
    return fixed(static_cast<double>(time) / 1000, 1) + " s";
}

inline std::string hex(std::uint64_t number)
{
    char text[24];
    std::snprintf(text, sizeof(text), "0x%llX", static_cast<unsigned long long>(number));
    return text;
}

inline const char* yes_no(bool answer)
{
    return answer ? "yes" : "no";
}

}
