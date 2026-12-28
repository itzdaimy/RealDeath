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
    arrived = false;
    return true;
}

bool Rescue::call_helicopter(std::uint64_t now)
{
    if (std::exchange(had_helicopter, true) || !helicopter.call(world.player(), {}, now))
        return false;
    help = &helicopter;
    arrived = false;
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
    admission.stop();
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
    truce.start(now);
    skip.reset();
    enter(Step::down, now);
}

void Rescue::help_arrived(std::uint64_t now)
{
    fallen = {world.position(world.player()), world.heading(world.player())};
    hospital = settings.hospital() ? nearest_hospital(fallen.place, settings) : nullptr;
    if (hospital && settings.stretcher())
        stretcher.start(help->crew(), world.player(), {}, now);
}

void Rescue::take_along(std::uint64_t now)
{
    if (stretcher.ready()) {
        stretcher.carry(body, now);
        return enter(Step::carried, now);
    }
    if (stretcher.step() != Stretcher::Step::away && stretcher.step() != Stretcher::Step::failed)
        return;
    ride.start(*help, body, {}, now);
    enter(Step::riding, now);
}

void Rescue::lie_on_stretcher(std::uint64_t now)
{
    if (prompt.done(world))
        stretcher.cut_short();
    truce.update(now);
    if (stretcher.step() == Stretcher::Step::away)
        return stop();
    if (!stretcher.over())
        return;
    stretcher.finish();
    if (stretcher.skipped()) {
        help->dismiss();
        return wake_up(now);
    }
    ride.start(*help, body, {}, now);
    enter(Step::riding, now);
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
    if ((help->here() || help->treated()) && !std::exchange(arrived, true))
        help_arrived(now);
    if (help->treated()) {
        truce.update(now);
        if (hospital)
            return take_along(now);
        body.get_up(world, health_after, now);
        world.log("rescue: up again " + seconds(death.since(now)) + " after dying");
        return enter(Step::rising, now);
    }
    if (help == &ambulance && ambulance.taking_long(now) && call_helicopter(now)) {
        world.log("rescue: the ambulance takes too long, a helicopter comes instead");
        return ambulance.call_off(now);
    }
    if (help->over()) {
        stretcher.stop();
        if (help == &ambulance ? call_helicopter(now) : !helicopter.took_off() && call_ambulance(now))
            return;
        tell("The " + std::string(help->name()) + " couldn't get to you.", now);
        return give_up(help->describe(), now);
    }
    truce.update(now);
}

void Rescue::ride_along(bool skip_held, std::uint64_t now)
{
    if (prompt.done(world))
        ride.cut_short();
    ride.update(skip_held, now);
    truce.update(now);
    if (ride.over())
        wake_up(now);
}

void Rescue::wake_up(std::uint64_t now)
{
    world.log("rescue: to " + std::string(hospital->name) + ", " + seconds(death.since(now)) + " after dying");
    ride.finish();
    truce.end();
    admission.start({hospital->bed, hospital->door.value_or(fallen)}, now);
    enter(Step::waking, now);
}

void Rescue::give_up(const std::string& reason, std::uint64_t now)
{
    world.log("rescue: normal respawn, " + reason);
    stretcher.stop();
    body.let_go(world, false);
    truce.end();
    help->dismiss();
    die(world, false);
    enter(Step::dying, now);
}

void Rescue::update(bool skip_held, std::uint64_t now)
{
    ambulance.update(now);
    helicopter.update(now);
    body.update(world, now);
    stretcher.update(at == Step::carried && skip_held, now);
    admission.update(now);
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
    if (!can_skip()) {
        prompt.hide();
        return objective.show(world, now < notice_until ? notice : "", now);
    }
    constexpr std::uint64_t a_moment = 600;
    if (now - since < a_moment)
        return;
    if (prompt.on() || !skip_held)
        prompt.show(world, "Skip", static_cast<std::int32_t>(Skip::hold_time), now);
    std::string words = at == Step::carried ? "The medics take you to the " + std::string(help->name()) + "." :
                        at == Step::riding    ? "You're on your way to the hospital." :
                        help->here()          ? "The medics are here." :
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
    case Step::carried: return lie_on_stretcher(now);
    case Step::riding: return ride_along(skip_held, now);
    case Step::waking:
        if (!admission.busy())
            enter(Step::ready, now);
        return;
    case Step::rising:
        if (body.busy())
            return;
        truce.end();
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
    stretcher.stop();
    ride.stop();
    admission.stop();
    body.let_go(world);
    truce.end();
    ambulance.dismiss();
    helicopter.dismiss();
    skip.reset();
    prompt.hide();
    objective.hide(world);
    notice_until = 0;
    enter(Step::left_alone, 0);
}

}
