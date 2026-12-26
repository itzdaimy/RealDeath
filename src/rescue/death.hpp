#pragma once

#include "world/world.hpp"

#include <string>

namespace realdeath {

class Death {
public:
    void update(const World& world, std::uint64_t now);
    void forget() { *this = {}; }

    bool dead() const { return signs.dead; }
    bool happened() const { return died != 0; }
    bool back() const { return died && returned; }
    bool taken_away() const { return moved != 0; }
    std::uint64_t since(std::uint64_t now) const { return died ? now - died : 0; }
    std::string story() const;

private:
    struct Signs {
        bool dead = false;
        bool player_dead = false;
        bool dying = false;
        bool ragdoll = false;
        bool black = false;
        std::uint32_t state = 0;
        std::int32_t kind = 0;
        bool operator==(const Signs&) const = default;
    };

    Signs read(const World& world, NativeHandle me) const;

    Signs signs;
    NativeHandle person;
    Vec3 last_place;
    float carried = 0;
    std::uint64_t died = 0;
    std::uint64_t black = 0;
    std::uint64_t moved = 0;
    std::uint64_t returned = 0;
};

void die(const World& world, bool force);
void set_health(const World& world, NativeHandle person, float part);
float health(const World& world, NativeHandle person);

}
