#pragma once

#include "world/world.hpp"

namespace realdeath {

class Fade {
public:
    explicit Fade(const World& world) : world(world) {}
    ~Fade() { in(0); }
    Fade(const Fade&) = delete;
    Fade& operator=(const Fade&) = delete;

    void out(int time);
    void in(int time);
    bool black() const;

private:
    const World& world;
    bool wanted = false;
};

}
