#include "rescue/death.hpp"
#include "game/text.hpp"

#include <algorithm>
#include <cmath>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr float far_jump = 40;
constexpr std::uint64_t quiet_time = 5'000;

}

Death::Signs Death::read(const World& world, NativeHandle me) const
{
    const auto& game = world.game;
    const auto is = [&](std::uint64_t native) { return game.read<bool>(native, me).value_or(false); };
    Signs now;
    now.dead = is(ENTITY::IS_ENTITY_DEAD);
    now.player_dead = game.read<bool>(PLAYER::IS_PLAYER_DEAD, 0).value_or(false);
    now.dying = is(PED::_IS_PED_DYING);
    now.ragdoll = is(PED::IS_PED_RAGDOLL);
    now.black = game.read<bool>(CAMERA::IS_SCREEN_FADED_OUT).value_or(false);
    now.state = game.read<std::uint32_t>(PED::_GET_PED_HEALTH_STATE, me).value_or(0);
    now.kind = game.read<std::int32_t>(PLAYER::_GET_PLAYER_DEATH_TYPE).value_or(0);
    return now;
}

void Death::update(const World& world, std::uint64_t now)
{
    const auto me = world.player();
    if (!me.valid())
        return;
    const auto fresh = read(world, me);
    const auto place = world.position(me);
    if (fresh.dead && (!died || returned)) {
        died = now;
        black = moved = returned = 0;
        carried = 0;
        last_place = place;
        person = me;
        world.log("death: at " + fixed(place.x, 0) + " " + fixed(place.y, 0) + " " + fixed(place.z, 0) + ", cause " +
                  hex(world.game.read<std::uint32_t>(PED::GET_PED_CAUSE_OF_DEATH, me).value_or(0)));
    }
    const bool following = died && (!returned || now - returned < quiet_time);
    if (following) {
        const auto time = "death: +" + std::to_string(now - died) + " ms, ";
        if (fresh != signs)
            world.log(time + "dead " + yes_no(fresh.dead) + ", player dead " + yes_no(fresh.player_dead) + ", dying " + yes_no(fresh.dying) +
                      ", ragdoll " + yes_no(fresh.ragdoll) + ", black " + yes_no(fresh.black) + ", state " + hex(fresh.state) + ", type " +
                      std::to_string(fresh.kind) + ", health " + fixed(health(world, me) * 100, 0) + "%");
        if (me != person)
            world.log(time + "the player is someone else now");
        if (const float jump = flat_distance(place, last_place); jump > far_jump) {
            carried += jump;
            moved = now;
            world.log(time + "moved " + fixed(jump, 0) + " m");
        }
        if (fresh.black && !black)
            black = now;
        if (!fresh.dead && !returned)
            returned = now;
    }
    signs = fresh;
    person = me;
    last_place = place;
}

std::string Death::story() const
{
    if (!died)
        return "You're alive";
    std::string text = signs.dead ? "Dead" : "You died";
    if (black)
        text += ", black after " + seconds(black - died);
    if (returned)
        text += ", alive after " + seconds(returned - died);
    if (moved)
        text += ", moved " + fixed(carried, 0) + " m";
    return text;
}

void die(const World& world, bool force)
{
    const auto me = world.player();
    if (force)
        world.game.run(PED::_FORCE_PED_DEATH, me, NativeHandle{}, std::uint32_t{0});
    else
        world.game.run(ENTITY::SET_ENTITY_HEALTH, me, 0, NativeHandle{}, false, false);
    world.log(std::string("dying, ") + (force ? "forced" : "health to zero"));
}

void set_health(const World& world, NativeHandle person, float part)
{
    const int most = world.game.read<std::int32_t>(PED::GET_PED_MAX_HEALTH, person).value_or(200);
    world.game.run(ENTITY::SET_ENTITY_HEALTH, person, std::max(1, static_cast<int>(static_cast<float>(most) * part)), NativeHandle{}, false, false);
}

float health(const World& world, NativeHandle person)
{
    const int most = world.game.read<std::int32_t>(PED::GET_PED_MAX_HEALTH, person).value_or(0);
    return most > 0 ? static_cast<float>(world.game.read<std::int32_t>(ENTITY::GET_ENTITY_HEALTH, person).value_or(0)) / static_cast<float>(most) : 0;
}

}
