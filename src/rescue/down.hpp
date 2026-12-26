#pragma once

#include "world/world.hpp"

#include <array>
#include <string_view>

namespace realdeath {

enum class Pose : std::uint8_t { relax, limp, knocked_out };
enum class Revival : std::uint8_t { resurrect, revive_injured, revive_dying, network };

inline constexpr std::array<std::string_view, 3> pose_names{"Relaxed", "Limp", "Knocked out"};
inline constexpr std::array<std::string_view, 4> revival_names{"Resurrect", "Revive injured", "Revive dying", "Network"};

void revive(const World& world, Revival way);

class Down {
public:
    bool start(const World& world, Pose pose, std::uint64_t now);
    void update(const World& world, std::uint64_t now);
    void get_up(const World& world, float health_part, std::uint64_t now);
    void let_go(const World& world, bool stand = true);

    bool on() const { return person.valid() && !rising; }
    bool busy() const { return person.valid(); }
    std::uint64_t time(std::uint64_t now) const { return person.valid() ? now - since : 0; }

private:
    void lie_down(const World& world) const;

    NativeHandle person;
    Pose pose = Pose::relax;
    std::uint64_t since = 0;
    std::uint64_t next = 0;
    std::uint64_t rising = 0;
};

}
