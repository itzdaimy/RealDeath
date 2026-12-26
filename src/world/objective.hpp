#pragma once

#include "world/world.hpp"

#include <string>

namespace realdeath {

class Objective {
public:
    void show(const World& world, const std::string& text, std::uint64_t now);
    void hide(const World& world);

private:
    std::uint32_t id = 0;
    std::string shown;
    std::uint64_t next_try = 0;
};

}
