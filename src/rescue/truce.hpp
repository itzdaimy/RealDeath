#pragma once

#include "game/heat.hpp"
#include "world/world.hpp"

namespace realdeath {

class Truce {
public:
    explicit Truce(const World& world) : world(world), can_cool(heat_known(world.host)) {}

    void start(std::uint64_t now);
    void update(std::uint64_t now);
    void end();
    bool on() const { return person.valid(); }

private:
    void ignore(bool on) const;
    void clear_stars(std::uint64_t now);
    void send_enemies_away() const;
    void cool_down(std::uint64_t now);

    const World& world;
    NativeHandle person;
    HeatSearch heat;
    std::uint64_t next = 0;
    std::uint64_t heat_at = 0;
    int looks = 0;
    bool can_cool = false;
};

}
