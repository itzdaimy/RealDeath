#pragma once

#include "world/world.hpp"

namespace realdeath {

class Steering {
public:
    void start(Vec3 medic, float facing, std::uint64_t now);
    void follow(Vec3 medic, float facing, std::uint64_t now);
    Vec3 place() const { return at; }
    float heading() const { return way; }
    std::string turned();

private:
    Vec3 at;
    Vec3 smooth;
    Vec3 speed;
    float way = 0;
    float medic_way = 0;
    float medic_turned = 0;
    float own_turned = 0;
    std::uint64_t last = 0;
};

}
