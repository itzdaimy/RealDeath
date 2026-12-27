#pragma once

#include "world/world.hpp"

#include <string>

namespace realdeath {

std::optional<Vec3> landing_spot(const World& world, Vec3 around, std::string& problem);
Vec3 hidden_sky(const World& world, Vec3 to, float away, float height);

}
