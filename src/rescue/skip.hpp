#pragma once

#include <algorithm>
#include <cstdint>

namespace realdeath {

class Skip {
public:
    static constexpr std::uint64_t hold_time = 1'000;

    bool update(bool held, std::uint64_t now)
    {
        if (!held) {
            since = 0;
            released = true;
        } else if (released && !since) {
            since = now;
        }
        progress = since ? std::min(1.f, static_cast<float>(now - since) / hold_time) : 0.f;
        if (progress < 1)
            return false;
        reset();
        return true;
    }

    void reset() { *this = {}; }
    float bar() const { return progress; }

private:
    std::uint64_t since = 0;
    float progress = 0;
    bool released = false;
};

}
