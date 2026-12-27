#include "world/landing.hpp"

#include <vise_game.hpp>

#include <array>
#include <cmath>
#include <numbers>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr float pi = std::numbers::pi_v<float>;
constexpr float open_sky = 40, deepest = 12;
constexpr float same_height = 6;
constexpr float skids = 3, rotor = 8;
constexpr float bump_under_skids = 0.5f, bump_under_rotor = 1.4f;
constexpr float waist = 1.5f;

enum class Ground : std::uint8_t { fine, too_high, water, blocked };

std::optional<float> first_thing_below(const vise::game::World& probe, Vec3 place)
{
    const auto ray = probe.raycast({place.x, place.y, place.z + open_sky}, {place.x, place.y, place.z - deepest});
    return ray && ray->hit ? std::optional(ray->coords.z) : std::nullopt;
}

bool free_between(const vise::game::World& probe, Vec3 from, Vec3 to)
{
    const auto ray = probe.raycast(from, to);
    return ray && !ray->hit;
}

Ground judge(const World& world, Vec3& spot)
{
    const vise::game::World probe(world.host);
    const auto ground = first_thing_below(probe, spot);
    if (!ground || std::abs(*ground - spot.z) > same_height)
        return Ground::too_high;
    spot.z = *ground;
    float water = 0;
    if (world.game.read<bool>(WATER::GET_WATER_HEIGHT_NO_WAVES, Vec3{spot.x, spot.y, spot.z + 1}, &water).value_or(false) && water > spot.z)
        return Ground::water;

    const auto even = [&](Vec3 place, float bump) {
        const auto below = first_thing_below(probe, place);
        return below && std::abs(*below - spot.z) < bump;
    };
    for (int i = 0; i < 8; ++i) {
        const float turn = static_cast<float>(i) * pi / 4;
        const auto tip = beside(spot, turn, 0, rotor);
        if (!even(beside(spot, turn, 0, skids), bump_under_skids) || !even(tip, bump_under_rotor) ||
            !free_between(probe, {spot.x, spot.y, spot.z + waist}, {tip.x, tip.y, tip.z + bump_under_rotor + waist}))
            return Ground::blocked;
    }
    return Ground::fine;
}

}

std::optional<Vec3> landing_spot(const World& world, Vec3 around, std::string& problem)
{
    std::array<int, 4> seen{};
    for (const float away : {16.f, 22.f, 28.f, 34.f, 40.f})
        for (int i = 0; i < 12; ++i) {
            auto spot = beside(around, static_cast<float>(i) * pi / 6, 0, away);
            const auto ground = judge(world, spot);
            if (ground == Ground::fine)
                return spot;
            ++seen[static_cast<std::size_t>(ground)];
        }
    problem = std::to_string(seen[1]) + " too high or low, " + std::to_string(seen[2]) + " in water, " + std::to_string(seen[3]) + " blocked";
    return std::nullopt;
}

Vec3 hidden_sky(const World& world, Vec3 to, float away, float height)
{
    const vise::game::World probe(world.host);
    const float behind = world.behind_camera();
    for (const float up : {height, height * 1.5f, height * 2})
        for (const float turn : {0.f, 0.5f, -0.5f, 1.f, -1.f})
            if (const auto place = beside(to, behind + turn, 0, away, up); free_between(probe, {to.x, to.y, to.z + height}, place))
                return place;
    return beside(to, behind, 0, away, height * 2);
}

}
