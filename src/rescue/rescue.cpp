#include "rescue/rescue.hpp"
#include "game/text.hpp"
#include "world/roads.hpp"

#include <utility>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr float health_after = 0.5f;
constexpr float too_deep = 0.5f;
constexpr std::uint64_t notice_time = 5'000;
constexpr std::uint64_t revive_time = 4'000;

}

void Rescue::enter(Step next, std::uint64_t now)
{
    at = next;
    since = now;
    next_look = 0;
    forced = false;
}

std::string Rescue::why_not(NativeHandle me) const
{
    const auto& game = world.game;
    if (const auto busy = game.named("VISE::_IS_MISSION_ACTIVE"); busy && game.read<bool>(busy).value_or(false))
        return "a mission is running";
    const float depth = game.read<float>(ENTITY::GET_ENTITY_SUBMERGED_LEVEL, me).value_or(0.f);
    if (depth > too_deep || game.read<bool>(PED::IS_PED_SWIMMING, me).value_or(false))
        return "you're in water, depth " + fixed(depth, 1);
    return {};
}

bool Rescue::call_ambulance(std::uint64_t now)
{
    if (std::exchange(had_ambulance, true) || !ambulance.call(world.player(), {paints[0], Look::uniform}, now))
        return false;
    help = &ambulance;
    return true;
}

bool Rescue::call_helicopter(std::uint64_t now)
{
    if (std::exchange(had_helicopter, true) || !helicopter.call(world.player(), {}, now))
        return false;
    help = &helicopter;
    return true;
}

bool Rescue::call_help(std::uint64_t now)
{
    had_ambulance = had_helicopter = false;
    if (road_distance(world, world.position(world.player()), remote_from_road))
        return call_ambulance(now) || call_helicopter(now);
    return call_helicopter(now) || call_ambulance(now);
}

void Rescue::bring_back(std::uint64_t now)
{
    revive(world, Revival::resurrect);
    world.game.run(ENTITY::SET_ENTITY_INVINCIBLE, world.player(), true);
    next_look = now + 500;
}

void Rescue::begin(std::uint64_t now)
{
    const auto me = world.player();
    if (const auto reason = why_not(me); !reason.empty()) {
        world.log("rescue: normal respawn, " + reason);
        return enter(Step::left_alone, now);
    }
    if (!call_help(now)) {
        tell("No ambulance can get to you here.", now);
        return enter(Step::left_alone, now);
    }
    enter(Step::reviving, now);
    bring_back(now);
}

void Rescue::lie_down(std::uint64_t now)
{
    const auto me = world.player();
    if (world.game.read<bool>(PED::IS_PED_IN_ANY_VEHICLE, me, false, false, false).value_or(false))
        world.game.run(TASK::CLEAR_PED_TASKS_IMMEDIATELY, me, false, false);
    set_health(world, me, health_after);
    body.start(world, Pose::relax, now);
    leave_alone(true);
    skip.reset();
    enter(Step::down, now);
}

void Rescue::leave_alone(bool on)
{
    const auto& game = world.game;
    if (on) {
        protected_one = world.player();
        if (game.read<std::int32_t>(PLAYER::GET_PLAYER_WANTED_LEVEL, protected_one).value_or(0) > 0)
            game.run(PLAYER::CLEAR_PLAYER_WANTED_LEVEL, protected_one);
    }
    if (!protected_one.valid())
        return;
    game.run(PLAYER::SET_POLICE_IGNORE_PLAYER, protected_one, on);
    game.run(PLAYER::SET_EVERYONE_IGNORE_PLAYER, protected_one, on);
    if (!on)
        protected_one = {};
}

void Rescue::wait_for_help(bool skip_held, std::uint64_t now)
{
    if (!body.on()) {
        world.log("rescue: stopped, the player changed");
        return stop();
    }
    if (death.dead()) {
        world.log("rescue: you died while down");
        stop();
        return;
    }
    if (skip.update(skip_held, now) || prompt.done(world))
        return give_up("skipped", now);
    if (help->treated()) {
        body.get_up(world, health_after, now);
        world.log("rescue: up again " + seconds(death.since(now)) + " after dying");
        return enter(Step::rising, now);
    }
    if (help == &ambulance && ambulance.taking_long(now) && call_helicopter(now)) {
        world.log("rescue: the ambulance takes too long, a helicopter comes instead");
        return ambulance.call_off(now);
    }
    if (help->over()) {
        if (help == &ambulance ? call_helicopter(now) : !helicopter.took_off() && call_ambulance(now))
            return;
        tell("The " + std::string(help->name()) + " couldn't get to you.", now);
        return give_up(help->describe(), now);
    }
    if (now >= next_look) {
        next_look = now + 1'000;
        leave_alone(true);
    }
}

void Rescue::give_up(const std::string& reason, std::uint64_t now)
{
    world.log("rescue: normal respawn, " + reason);
    body.let_go(world, false);
    leave_alone(false);
    help->dismiss();
    die(world, false);
    enter(Step::dying, now);
}

void Rescue::update(bool skip_held, std::uint64_t now)
{
    ambulance.update(now);
    helicopter.update(now);
    body.update(world, now);
    step(skip_held, now);
    talk(skip_held, now);
}

void Rescue::tell(std::string words, std::uint64_t now)
{
    notice = std::move(words);
    notice_until = now + notice_time;
}

void Rescue::talk(bool skip_held, std::uint64_t now)
{
    if (at != Step::down) {
        prompt.hide();
        return objective.show(world, now < notice_until ? notice : "", now);
    }
    constexpr std::uint64_t a_moment = 600;
    if (now - since < a_moment)
        return;
    if (prompt.on() || !skip_held)
        prompt.show(world, "Skip", static_cast<std::int32_t>(Skip::hold_time), now);
    std::string words = help->here()          ? "The medics are here." :
                        help == &helicopter ? "A helicopter is on its way." :
                                              "An ambulance is on its way.";
    if (!prompt.on())
        words += " Hold B or Backspace to skip.";
    objective.show(world, words, now);
}

void Rescue::step(bool skip_held, std::uint64_t now)
{
    switch (at) {
    case Step::ready:
        if (death.dead())
            begin(now);
        return;
    case Step::reviving:
        if (!death.dead())
            return lie_down(now);
        if (now - since > revive_time) {
            world.log("rescue: normal respawn, reviving didn't work");
            return stop();
        }
        if (now >= next_look) {
            world.log("rescue: still dead after " + seconds(now - since) + ", state " +
                      hex(world.game.read<std::uint32_t>(PED::_GET_PED_HEALTH_STATE, world.player()).value_or(0)) + ", trying again");
            bring_back(now);
        }
        return;
    case Step::down: return wait_for_help(skip_held, now);
    case Step::rising:
        if (body.busy())
            return;
        leave_alone(false);
        return enter(Step::ready, now);
    case Step::dying:
        if (death.dead())
            return enter(Step::left_alone, now);
        if (now - since > 2'000 && !std::exchange(forced, true))
            die(world, true);
        if (now - since > 6'000)
            enter(Step::ready, now);
        return;
    case Step::left_alone:
        if (!death.dead())
            enter(Step::ready, now);
        return;
    }
}

void Rescue::stop()
{
    if (at == Step::reviving)
        world.game.run(ENTITY::SET_ENTITY_INVINCIBLE, world.player(), false);
    body.let_go(world);
    leave_alone(false);
    ambulance.dismiss();
    helicopter.dismiss();
    skip.reset();
    prompt.hide();
    objective.hide(world);
    notice_until = 0;
    enter(Step::left_alone, 0);
}

}
