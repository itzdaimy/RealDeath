#include "rescue/helicopter.hpp"
#include "game/text.hpp"
#include "world/landing.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr int fly_there = 4, land_there = 18;
constexpr float cruise_speed = 40, landing_speed = 30, first_push = 15;
constexpr float flying_height = 60;
constexpr float hover_height = 20;
constexpr float above_spot = 8, nearly_above_spot = 25;
constexpr float standing_height = 3.5f;
constexpr float longest_walk = 150;
constexpr float side_by_side = 0.9f;
constexpr std::uint64_t longest_wait = 90'000;
constexpr std::uint64_t patience = 10'000;
constexpr std::uint64_t settle_time = 1'200;
constexpr int pilot_seat = -1, front_seat = 0;

}

void Helicopter::enter(Step next, std::uint64_t now)
{
    at = next;
    since = now;
    next_line = 0;
}

void Helicopter::fail(std::string reason)
{
    if (treated()) {
        pilot.leave_to_game();
        medic.leave_to_game();
        helper.leave_to_game();
        world.leave_to_game(id);
    }
    dismiss();
    why = std::move(reason);
    at = Step::failed;
    world.log("helicopter: " + why);
}

bool Helicopter::call(NativeHandle person, const Order& wanted, std::uint64_t now)
{
    dismiss();
    why.clear();
    flew = false;
    order = wanted;
    patient = person;
    called = now;
    const auto place = world.position(patient);
    std::string problem;
    const auto ground = landing_spot(world, place, problem);
    if (!ground) {
        fail("There's nowhere to land, " + problem);
        return false;
    }
    spot = *ground;
    start = hidden_sky(world, spot, order.away, flying_height);
    id = world.spawn(World::Kind::vehicle, vise::game::model_hash64(order.paint.model), start, heading_to(start, spot), now);
    if (!id) {
        fail("The game refused this helicopter");
        return false;
    }
    world.log("helicopter: called, " + std::string(order.paint.name) + ", " + fixed(flat_distance(start, place), 0) + " m away and " +
              fixed(start.z - place.z, 0) + " m up, lands " + fixed(flat_distance(spot, place), 0) + " m from you");
    enter(Step::coming, now);
    return true;
}

void Helicopter::hold()
{
    const auto car = world.entity(id);
    world.game.run(ENTITY::FREEZE_ENTITY_POSITION, car, true);
    world.game.run(ENTITY::SET_ENTITY_COORDS_NO_OFFSET, car, start, false, false, false, 0.f);
    world.game.run(ENTITY::SET_ENTITY_HEADING, car, heading_to(start, spot));
}

void Helicopter::bring_crew(std::uint64_t now)
{
    const auto car = world.entity(id);
    const float facing = heading_to(start, spot);
    world.game.run(VEHICLE::_APPLY_VEHICLE_PRESET_BY_HASH, car, order.paint.preset);
    const int first = medic_seat();
    if (pilot.call(male_medic, order.look, beside(start, facing, -4, 2), facing, now, {car, pilot_seat}) &&
        medic.call(male_medic, order.look, beside(start, facing, -4, -2), facing, now, {car, first}) &&
        helper.call(female_medic, order.look, beside(start, facing, 4, -2), facing, now, {car, first + 1}))
        return enter(Step::boarding, now);
    fail("No crew for the helicopter");
}

int Helicopter::medic_seat() const
{
    return world.seats(world.entity(id)) > 3 ? 1 : 0;
}

void Helicopter::set_off(std::uint64_t now)
{
    const auto car = world.entity(id);
    const auto& game = world.game;
    world.log("helicopter: takes off after " + seconds(now - called) + ", inside: pilot " + yes_no(world.seated(pilot.body())) + ", medics " +
              yes_no(world.seated(medic.body())) + " and " + yes_no(world.seated(helper.body())));
    game.run(ENTITY::FREEZE_ENTITY_POSITION, car, false);
    game.run(VEHICLE::SET_VEHICLE_ENGINE_ON, car, true, true, false);
    game.run(VEHICLE::SET_HELI_BLADES_FULL_SPEED, car);
    game.run(VEHICLE::SET_VEHICLE_FORWARD_SPEED, car, first_push, false);
    game.run(PED::SET_DRIVER_ABILITY, pilot.body(), 1.f);
    flew = true;
    lowering = false;
    head_for_spot();
    enter(Step::flying, now);
    closest = still_at = 10'000;
    closer_since = still_since = now;
}

void Helicopter::fly(Vec3 to, int mission, float speed)
{
    constexpr float close_enough = 4, any_heading = -1, usual_slowdown = -1;
    constexpr int lowest = 30, usual_flags = 0;
    world.game.run(TASK::TASK_HELI_MISSION, pilot.body(), world.entity(id), NativeHandle{}, NativeHandle{}, to, mission, speed, close_enough,
                   any_heading, lowest, usual_slowdown, usual_flags, Vec3{}, Vec3{});
}

void Helicopter::head_for_spot()
{
    if (order.landing == Landing::by_pilot)
        fly(spot, land_there, landing_speed);
    else
        fly({spot.x, spot.y, spot.z + hover_height}, fly_there, landing_speed);
}

float Helicopter::height() const
{
    const auto car = world.entity(id);
    return world.game.read<float>(ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND, car, false).value_or(world.position(car).z - spot.z);
}

void Helicopter::approach(std::uint64_t now)
{
    const auto car = world.entity(id);
    const auto place = world.position(car);
    const float away = flat_distance(place, spot), up = height();
    mark.show(world, place);
    if (now >= next_line) {
        next_line = now + 5'000;
        world.log("helicopter: " + fixed(away, 0) + " m to go, " + fixed(up, 1) + " m up at " + fixed(world.speed(car) * 3.6f, 0) + " km/h, mission " +
                  std::to_string(world.game.read<std::int32_t>(TASK::GET_ACTIVE_VEHICLE_MISSION_TYPE, car).value_or(-1)));
    }
    if (std::abs(up - still_at) > 0.15f) {
        still_at = up;
        still_since = now;
    }
    if (up < standing_height && away < longest_walk && now - still_since > settle_time)
        return touch_down(place, up, now);
    if (now - called > longest_wait)
        return fail("The helicopter didn't get to you, " + fixed(away, 0) + " m away and " + fixed(up, 0) + " m up");
    if (!lowering && order.landing == Landing::by_mod && away < above_spot)
        lowering = true;
    if (lowering)
        return lower(place, up);

    const float left = away + up;
    if (left < closest - 3) {
        closest = left;
        closer_since = now;
    } else if (now - closer_since > patience) {
        lowering = away < nearly_above_spot;
        world.log("helicopter: no closer at " + fixed(away, 0) + " m and " + fixed(up, 0) + " m up, " +
                  (lowering ? "the mod brings it down" : "asked again"));
        if (!lowering)
            head_for_spot();
        closest = left;
        closer_since = now;
    }
}

void Helicopter::lower(Vec3 place, float up)
{
    const auto drift = [&](float left) { return up > standing_height ? std::clamp(left / 2, -3.f, 3.f) : 0.f; };
    const Vec3 down{drift(spot.x - place.x), drift(spot.y - place.y), -std::clamp(up * 0.4f, 1.f, 5.f)};
    world.game.run(ENTITY::SET_ENTITY_VELOCITY, world.entity(id), down);
}

void Helicopter::touch_down(Vec3 place, float up, std::uint64_t now)
{
    world.log("helicopter: landed after " + seconds(now - called) + ", " + fixed(flat_distance(place, world.position(patient)), 0) +
              " m from you, sits " + fixed(up, 1) + " m high" + (lowering ? ", brought down by the mod" : ""));
    if (lowering)
        fly({place.x, place.y, place.z - up}, land_there, landing_speed);
    medic.help(patient, cares[0], side_by_side, now);
    helper.help(patient, cares[1], -side_by_side, now);
    enter(Step::helping, now);
}

bool Helicopter::take_along(NativeHandle passenger, int seat, std::uint64_t now)
{
    const auto car = world.entity(id);
    if ((at != Step::helping && at != Step::leaving) || !car.valid())
        return false;
    const int seats = world.seats(car), first = medic_seat();
    world.log("helicopter: " + std::to_string(seats) + " seats");
    if (first == front_seat || seat <= front_seat || seat > seats - 2)
        return false;
    medic.board(seat == first ? front_seat : first, now);
    helper.board(seat == first + 1 ? front_seat : first + 1, now);
    world.game.run(PED::SET_PED_INTO_VEHICLE, passenger, car, seat);
    leave(now);
    return true;
}

void Helicopter::leave(std::uint64_t now)
{
    constexpr float far_away = 1'500;
    mark.hide(world);
    fly(beside(spot, heading_to(spot, start), 0, far_away, flying_height * 2), fly_there, cruise_speed);
    world.log("helicopter: flies off");
    enter(Step::leaving, now);
}

void Helicopter::update(std::uint64_t now)
{
    if (at == Step::away || at == Step::gone || at == Step::failed)
        return;
    const auto car = world.entity(id);
    if (!car.valid()) {
        if (at != Step::coming || !world.waiting(id))
            fail(at == Step::coming ? "The helicopter didn't appear" : "The helicopter disappeared");
        return;
    }
    if (at != Step::coming) {
        pilot.update(now);
        medic.update(now);
        helper.update(now);
    }
    if (world.dead(car))
        return fail("The helicopter is wrecked");
    if (at != Step::coming && pilot.step() == Medic::Step::failed)
        return fail("The pilot is gone: " + pilot.problem());

    switch (at) {
    case Step::coming:
        if (std::exchange(held, true))
            bring_crew(now);
        else
            hold();
        return;
    case Step::boarding:
        for (const auto* person : {&medic, &helper})
            if (person->step() == Medic::Step::failed)
                return fail("A medic is gone: " + person->problem());
        if (pilot.step() == Medic::Step::ready && medic.step() == Medic::Step::ready && helper.step() == Medic::Step::ready)
            set_off(now);
        return;
    case Step::flying: return approach(now);
    case Step::helping:
        if (medic.finished() && helper.finished())
            leave(now);
        return;
    case Step::leaving: {
        const float away = flat_distance(world.position(car), world.position(world.player()));
        if (away > 900 || (away > 150 && !world.in_view(car)) || now - since > longest_wait) {
            dismiss();
            at = Step::gone;
        }
        return;
    }
    default: return;
    }
}

void Helicopter::dismiss()
{
    mark.hide(world);
    helper.dismiss();
    medic.dismiss();
    pilot.dismiss();
    world.remove(id);
    id = 0;
    held = false;
    at = Step::away;
}

std::string Helicopter::describe() const
{
    switch (at) {
    case Step::away: return "No helicopter";
    case Step::coming: return "The helicopter is being made";
    case Step::boarding: return "The crew gets in";
    case Step::flying:
        return (lowering ? "The mod brings it down, " : "On its way, ") + fixed(flat_distance(world.position(world.entity(id)), spot), 0) + " m and " +
               fixed(height(), 0) + " m up";
    case Step::helping: return medic.describe();
    case Step::leaving: return treated() ? "The helicopter flies off" : "The medics can't get to you";
    case Step::gone: return "The helicopter is gone";
    case Step::failed: return why;
    }
    return {};
}

}
