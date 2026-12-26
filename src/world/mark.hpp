#pragma once

#include "world/world.hpp"

namespace realdeath {

class Mark {
public:
    void show(const World& world, Vec3 place);
    void hide(const World& world);

private:
    std::int32_t blip = 0;
    Vec3 at;
};

}
