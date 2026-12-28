#include "rescue/steering.hpp"
#include "game/text.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace realdeath {

namespace {

constexpr float pi = std::numbers::pi_v<float>;
constexpr float calmness = 1.5f, turn_speed = 2, moving = 0.3f;
constexpr float arm_room = 0.2f, widest_turn = 0.6f;

float between(float from, float to)
{
    return std::remainder(to - from, 2 * pi);
}

}

void Steering::start(Vec3 medic, float facing, std::uint64_t now)
{
    at = smooth = medic;
    speed = {};
    way = medic_way = facing;
    medic_turned = own_turned = 0;
    last = now;
}

void Steering::follow(Vec3 medic, float facing, std::uint64_t now)
{
    const float time = std::min(static_cast<float>(now - last) / 1'000, 0.1f);
    last = now;
    const auto ease = [&](float real, float& eased, float& pace) {
        const float behind = real - eased;
        pace += behind * calmness * calmness * time;
        eased += (pace + 2 * calmness * behind) * time;
    };
    ease(medic.x, smooth.x, speed.x);
    ease(medic.y, smooth.y, speed.y);

    const float before = way;
    if (std::hypot(speed.x, speed.y) > moving)
        way += between(way, heading_to({}, speed)) * std::min(turn_speed * time, 1.f);
    way = facing + std::clamp(between(facing, way), -widest_turn, widest_turn);
    const float right = std::cos(way) * (smooth.x - medic.x) + std::sin(way) * (smooth.y - medic.y);
    at = beside(medic, way, std::clamp(right, -arm_room, arm_room), 0);

    own_turned += std::abs(between(before, way));
    medic_turned += std::abs(between(std::exchange(medic_way, facing), facing));
}

std::string Steering::turned()
{
    const auto degrees = [](float& turned) { return fixed(std::exchange(turned, 0.f) * 180 / pi, 0); };
    const auto medic = degrees(medic_turned);
    return "the medic turned " + medic + " degrees and the gurney " + degrees(own_turned);
}

}
