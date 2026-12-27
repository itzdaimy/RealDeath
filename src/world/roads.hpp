#pragma once

#include "world/world.hpp"

namespace realdeath {

struct Road {
    Vec3 position;
    float heading = 0;
};

std::optional<Road> nearest_road(const World& world, Vec3 to);
std::optional<float> road_distance(const World& world, Vec3 from, float within);
std::optional<Road> hidden_road(const World& world, Vec3 around, float away, float highest, bool only_behind = false);

}
