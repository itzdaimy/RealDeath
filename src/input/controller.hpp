#pragma once

#include "input/dualsense.hpp"

#include <string>

namespace realdeath {

bool key_down(int key);

class Controller {
public:
    std::optional<Held> read(std::uint64_t now);
    std::string describe() const;
    void release() { dualsense.close(); }

private:
    DualSense dualsense;
    std::array<std::uint64_t, 4> next_look{};
    bool sdl = false;
    bool xinput = false;
};

}
