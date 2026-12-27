#include "rescue/truce.hpp"
#include "world/people.hpp"

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr float enemies_within = 80;
constexpr float any_way = 40'000;
constexpr std::uint64_t first_look = 500, look_again = 1'500;

}

void Truce::ignore(bool on) const
{
    world.game.run(PLAYER::SET_POLICE_IGNORE_PLAYER, person, on);
    world.game.run(PLAYER::SET_EVERYONE_IGNORE_PLAYER, person, on);
}

void Truce::clear_stars(std::uint64_t now)
{
    const auto stars = world.game.read<std::int32_t>(PLAYER::GET_PLAYER_WANTED_LEVEL, person).value_or(0);
    if (stars <= 0)
        return;
    world.game.run(PLAYER::CLEAR_PLAYER_WANTED_LEVEL, person);
    world.log("truce: " + std::to_string(stars) + " stars cleared");
    looks = 2;
    if (!heat_at)
        heat_at = now + first_look;
}

void Truce::send_enemies_away() const
{
    const auto& game = world.game;
    int sent = 0;
    for (const auto other : people_near(game, world.position(person), enemies_within)) {
        if (other == person || world.dead(other) || game.read<bool>(ENTITY::IS_ENTITY_A_MISSION_ENTITY, other).value_or(false) ||
            !game.read<bool>(PED::IS_PED_IN_COMBAT, other, person).value_or(false))
            continue;
        game.run(TASK::CLEAR_PED_TASKS, other, false, false);
        if (!world.seated(other))
            game.run(TASK::TASK_WANDER_STANDARD, other, any_way, 0);
        ++sent;
    }
    if (sent)
        world.log("truce: " + std::to_string(sent) + " enemies sent away");
}

void Truce::cool_down(std::uint64_t now)
{
    if (!can_cool || !heat_at || now < heat_at || heat.busy())
        return;
    if (!heat.running()) {
        if (!heat.start())
            heat_at = 0;
        return;
    }
    const int cleared = heat.clear();
    heat.cancel();
    world.log("truce: heat cleared " + std::to_string(cleared));
    heat_at = --looks > 0 ? now + look_again : 0;
}

void Truce::start(std::uint64_t now)
{
    person = world.player();
    if (!person.valid())
        return;
    looks = 1;
    heat_at = now + first_look;
    next = 0;
    update(now);
}

void Truce::update(std::uint64_t now)
{
    if (!on())
        return;
    cool_down(now);
    if (now < next)
        return;
    next = now + 1'000;
    clear_stars(now);
    ignore(true);
    send_enemies_away();
}

void Truce::end()
{
    if (!on())
        return;
    heat.cancel();
    ignore(false);
    person = {};
}

}
