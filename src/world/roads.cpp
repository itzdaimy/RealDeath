#include "world/roads.hpp"

#include <vise_game.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr float pi = std::numbers::pi_v<float>;

std::optional<Road> checked(Vec3 position, float heading)
{
    if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z) || !std::isfinite(heading))
        return std::nullopt;
    return Road{position, heading};
}

std::optional<Road> road_towards(const World& world, Vec3 from, Vec3 to)
{
    vise::game::AlignedVec3 place{};
    float heading = 0;
    if (!world.game.read<bool>(PATH::GET_NTH_CLOSEST_VEHICLE_NODE_FAVOUR_DIRECTION, from, to, 1, &place, &heading, std::uint64_t{0}, 1)
             .value_or(false))
        return std::nullopt;
    return checked(place.to_vec3(), heading);
}

}

std::optional<Road> nearest_road(const World& world, Vec3 to)
{
    vise::game::AlignedVec3 place{};
    float heading = 0;
    if (!world.game.read<bool>(PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, to, &place, &heading, 1).value_or(false))
        return std::nullopt;
    return checked(place.to_vec3(), heading);
}

std::optional<float> road_distance(const World& world, Vec3 from, float within)
{
    constexpr float same_level = 20;
    std::optional<float> nearest;
    const auto look = [&](Vec3 place) {
        const auto road = road_towards(world, place, from);
        if (!road || std::abs(road->position.z - from.z) > same_level)
            return;
        if (const float away = flat_distance(road->position, from); away <= within)
            nearest = std::min(nearest.value_or(away), away);
    };
    look(from);
    for (int i = 0; i < 8; ++i)
        look(beside(from, static_cast<float>(i) * pi / 4, 0, within * 0.7f));
    return nearest;
}

std::optional<Road> hidden_road(const World& world, Vec3 around, float away, float highest, bool only_behind)
{
    constexpr float step = pi / 8;
    const float behind = world.behind_camera();
    const auto search = [&](int first, int last) -> std::optional<Road> {
        std::optional<Road> spare;
        for (const float reach : {away, away * 1.25f, away * 0.8f})
            for (int i = first; i < last; ++i) {
                const float turn = static_cast<float>((i + 1) / 2) * (i % 2 ? step : -step);
                auto road = road_towards(world, beside(around, behind + turn, 0, reach), around);
                if (!road || std::abs(road->position.z - around.z) > highest)
                    continue;
                const float real = flat_distance(road->position, around);
                if (real < away * 0.6f || real > away * 1.8f)
                    continue;
                const float facing = std::cos(road->heading - heading_to(road->position, around));
                if (facing > 0.5f)
                    return road;
                if (facing < 0)
                    road->heading += pi;
                if (!spare)
                    spare = road;
            }
        return spare;
    };
    const auto road = search(0, 8);
    return road || only_behind ? road : search(8, 16);
}

}
