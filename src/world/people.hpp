#pragma once

#include "world/world.hpp"

#include <vector>

namespace realdeath {

std::vector<NativeHandle> people_near(const Game& game, Vec3 place, float radius);
std::vector<NativeHandle> passers_by(const World& world, Vec3 place, float radius);

class Clothes {
public:
    bool copy(const Game& game, NativeHandle from);
    bool put_on(const Game& game, NativeHandle person);
    bool ready() const { return set.has_value(); }
    void release(const Game& game);

private:
    std::optional<std::uint32_t> set;
};

void show(const Game& game, NativeHandle person);
void calm(const World& world, NativeHandle person);
bool walk_to(const World& world, NativeHandle person, Vec3 place, float pace);

}
