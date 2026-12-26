#include "world/roads.hpp"

#include <vise_game.hpp>

#include <cmath>
#include <numbers>

namespace realdeath {

using namespace vise::natives;

namespace {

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

std::optional<Road> hidden_road(const World& world, Vec3 around, float away, float highest, bool only_behind)
{
    constexpr float pi = std::numbers::pi_v<float>, step = pi / 8;
    const auto camera = vise::game::Camera(world.host).cam_forward();
    const float behind = std::atan2(camera.x, -camera.y);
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
