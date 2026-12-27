#include "rescue/ambulance.hpp"
#include "game/text.hpp"
#include "world/roads.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr std::uint32_t oncoming_traffic = 0x200;
constexpr std::uint32_t rushing = 786468 | oncoming_traffic, calmly = 786603;
constexpr float rush_speed = 26, near_speed = 9, calm_speed = 14, ride_speed = 20;
constexpr float near_patient = 45;
constexpr float stopping_distance = 22;
constexpr float same_height = 12, any_height = 60;
constexpr float hop_distance = 50;
constexpr float wrong_way = 50;
constexpr float walking_distance = 65, longest_walk = 200;
constexpr std::uint64_t longest_wait = 90'000, long_wait = 40'000;
constexpr std::uint64_t patience = 5'000;
constexpr float side_by_side = 0.9f;
constexpr int driver_seat = -1, medic_seat = 0;

}

void Ambulance::enter(Step next, std::uint64_t now)
{
    at = next;
    since = now;
    next_look = next_line = 0;
}

void Ambulance::fail(std::string reason)
{
    if (treated()) {
        driver.leave_to_game();
        medic.leave_to_game();
        world.leave_to_game(id);
    }
    dismiss();
    why = std::move(reason);
    at = Step::failed;
    world.log("ambulance: " + why);
}

bool Ambulance::call(NativeHandle person, const Order& wanted, std::uint64_t now)
{
    dismiss();
    why.clear();
    order = wanted;
    patient = person;
    const auto place = world.position(patient);
    const auto stop = nearest_road(world, place);
    std::optional<Road> road;
    for (const auto& [away, height] : {std::pair{order.away, same_height}, {order.away, any_height}, {order.away * 2, any_height}, {order.away * 4, any_height}})
        if (!road)
            road = hidden_road(world, place, away, height);
    if (!road) {
        fail("There's no road for the ambulance to start from");
        return false;
    }
    const bool by_the_road = stop && std::abs(stop->position.z - place.z) < same_height;
    target = by_the_road ? stop->position : place;
    called = now;
    stopping = asked = false;
    id = world.spawn(World::Kind::vehicle, vise::game::model_hash64(order.paint.model),
                     {road->position.x, road->position.y, road->position.z + 0.5f}, road->heading, now);
    if (!id) {
        fail("The game refused this ambulance");
        return false;
    }
    world.log("ambulance: called, " + fixed(flat_distance(road->position, place), 0) + " m away, stops " +
              fixed(flat_distance(target, place), 0) + " m from you, " + (stop ? "next to a road" : "off the road"));
    enter(Step::coming, now);
    return true;
}

void Ambulance::bring_crew(std::uint64_t now)
{
    const auto car = world.entity(id);
    const auto place = world.position(car);
    const float facing = world.heading(car);
    world.game.run(VEHICLE::_APPLY_VEHICLE_PRESET_BY_HASH, car, order.paint.preset);
    if (driver.call(male_medic, order.look, beside(place, facing, -2.5f, 1), facing, now) &&
        medic.call(female_medic, order.look, beside(place, facing, 2.5f, 1), facing, now))
        return enter(Step::boarding, now);
    fail("No crew for the ambulance");
}

void Ambulance::set_off(std::uint64_t now)
{
    const auto car = world.entity(id);
    const auto& game = world.game;
    driver.sit_in(car, driver_seat);
    medic.sit_in(car, medic_seat);
    game.run(VEHICLE::SET_VEHICLE_ENGINE_ON, car, true, true, false);
    siren(true);
    game.run(PED::SET_DRIVER_ABILITY, driver.body(), 1.f);
    game.run(PED::SET_DRIVER_AGGRESSIVENESS, driver.body(), 0.5f);
    head_for_patient();
    world.log("ambulance: on its way after " + seconds(now - since) + " of getting in");
    enter(Step::driving, now);
    closest = started_at = left();
    closer_since = now;
}

void Ambulance::head_for_patient()
{
    const auto& game = world.game;
    const float speed = left() < near_patient ? near_speed : rush_speed;
    game.run(TASK::TASK_VEHICLE_DRIVE_TO_COORD, driver.body(), world.entity(id), target, speed, 1, std::uint32_t{0}, rushing, stopping_distance / 2, -1.f);
    game.run(TASK::SET_DRIVE_TASK_DRIVING_STYLE, driver.body(), rushing);
}

void Ambulance::siren(bool on)
{
    world.game.run(VEHICLE::_SET_VEHICLE_SPECIAL_LIGHTS, world.entity(id), on);
}

float Ambulance::left() const
{
    const auto place = world.position(world.entity(id));
    return std::min(flat_distance(place, target), flat_distance(place, world.position(patient)));
}

void Ambulance::drive(std::uint64_t now)
{
    const auto car = world.entity(id);
    const float away = left(), speed = world.speed(car);
    mark.show(world, world.position(car));
    const auto is = [&](std::uint64_t native) { return world.game.read<bool>(native, car).value_or(false); };
    if (now >= next_line) {
        next_line = now + 5'000;
        world.log("ambulance: " + fixed(away, 0) + " m to go at " + fixed(speed * 3.6f, 0) + " km/h, siren " +
                  yes_no(is(VEHICLE::IS_VEHICLE_SIREN_ON)) + ", sound " + yes_no(is(VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON)));
    }
    if (away < stopping_distance && !stopping)
        stop_here();
    if (stopping && speed < 2) {
        world.log("ambulance: here after " + seconds(now - called));
        world.game.run(VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS, car, true);
        medic.help(patient, cares[0], side_by_side, now);
        driver.help(patient, cares[1], -side_by_side, now);
        return enter(Step::helping, now);
    }
    if (now - called > longest_wait)
        return fail("The ambulance didn't get to you, " + fixed(away, 0) + " m away");
    if (now >= next_look) {
        next_look = now + 1'000;
        if (!is(VEHICLE::IS_VEHICLE_SIREN_ON)) {
            world.log("ambulance: the siren was off");
            siren(true);
        }
        if (away < near_patient)
            world.game.run(TASK::SET_DRIVE_TASK_CRUISE_SPEED, driver.body(), near_speed);
    }
    if (away < closest - 5) {
        closest = away;
        closer_since = now;
    } else if (now - closer_since > patience) {
        ask_again(away);
        closest = left();
        closer_since = now;
    }
}

void Ambulance::stop_here()
{
    constexpr float within = 10;
    constexpr int for_seconds = 3;
    stopping = true;
    world.game.run(VEHICLE::BRING_VEHICLE_TO_HALT, world.entity(id), within, for_seconds, false, false);
}

void Ambulance::ask_again(float away)
{
    const auto car = world.entity(id);
    const auto place = world.position(patient);
    auto road = away < walking_distance || world.in_view(car) ? std::nullopt : hidden_road(world, place, hop_distance, any_height, true);
    if (road && flat_distance(road->position, place) > away - 15)
        road.reset();
    if (away < walking_distance || (!road && asked && away < longest_walk)) {
        stop_here();
        world.log("ambulance: no closer at " + fixed(away, 0) + " m, the medics walk");
        return;
    }
    asked = true;
    if (road) {
        world.game.run(ENTITY::SET_ENTITY_COORDS_NO_OFFSET, car, Vec3{road->position.x, road->position.y, road->position.z + 0.5f}, false, false,
                       false, 0.f);
        world.game.run(ENTITY::SET_ENTITY_HEADING, car, road->heading);
        world.log("ambulance: no closer at " + fixed(away, 0) + " m, put on a road " + fixed(flat_distance(road->position, place), 0) + " m away");
    } else {
        world.log("ambulance: no closer at " + fixed(away, 0) + " m, asked again");
    }
    head_for_patient();
}

bool Ambulance::taking_long(std::uint64_t now) const
{
    return at == Step::driving && !stopping && left() > near_patient && (left() > started_at + wrong_way || now - called > long_wait);
}

void Ambulance::call_off(std::uint64_t now)
{
    if (at == Step::driving)
        leave(now);
}

bool Ambulance::take_along(NativeHandle passenger, int seat, std::uint64_t now)
{
    const auto car = world.entity(id);
    if ((at != Step::helping && at != Step::leaving) || !car.valid())
        return false;
    const int seats = world.seats(car);
    world.log("ambulance: " + std::to_string(seats) + " seats");
    if (seat <= medic_seat || seat > seats - 2)
        return false;
    driver.board(driver_seat, now);
    medic.board(medic_seat, now);
    world.game.run(PED::SET_PED_INTO_VEHICLE, passenger, car, seat);
    carrying = true;
    leave(now);
    return true;
}

void Ambulance::leave(std::uint64_t now)
{
    const auto car = world.entity(id);
    const auto& game = world.game;
    siren(carrying);
    if (carrying)
        game.run(VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS, car, false);
    mark.hide(world);
    game.run(TASK::TASK_VEHICLE_DRIVE_WANDER, driver.body(), car, carrying ? ride_speed : calm_speed, carrying ? rushing : calmly, true);
    world.log(std::string("ambulance: drives off") + (carrying ? " with you" : ""));
    enter(Step::leaving, now);
}

void Ambulance::update(std::uint64_t now)
{
    if (at == Step::away || at == Step::gone || at == Step::failed)
        return;
    const auto car = world.entity(id);
    if (!car.valid()) {
        if (at != Step::coming || !world.waiting(id))
            fail(at == Step::coming ? "The ambulance didn't appear" : "The ambulance disappeared");
        return;
    }
    if (at != Step::coming) {
        driver.update(now);
        medic.update(now);
    }
    if (world.dead(car))
        return fail("The ambulance is wrecked");
    if (at != Step::coming && driver.step() == Medic::Step::failed)
        return fail("The driver is gone: " + driver.problem());

    switch (at) {
    case Step::coming:
        if (std::exchange(painted, true))
            bring_crew(now);
        return;
    case Step::boarding:
        if (medic.step() == Medic::Step::failed)
            return fail("The medic is gone: " + medic.problem());
        if (driver.step() == Medic::Step::ready && medic.step() == Medic::Step::ready)
            set_off(now);
        return;
    case Step::driving: return drive(now);
    case Step::helping:
        if (medic.finished() && driver.finished())
            leave(now);
        return;
    case Step::leaving: {
        const float away = flat_distance(world.position(car), world.position(world.player()));
        if (away > 200 || (away > 60 && !world.in_view(car)) || now - since > longest_wait) {
            dismiss();
            at = Step::gone;
        }
        return;
    }
    default: return;
    }
}

void Ambulance::dismiss()
{
    mark.hide(world);
    medic.dismiss();
    driver.dismiss();
    world.remove(id);
    id = 0;
    painted = carrying = false;
    at = Step::away;
}

std::string Ambulance::describe() const
{
    switch (at) {
    case Step::away: return "No ambulance";
    case Step::coming: return "The ambulance is being made";
    case Step::boarding: return "The crew gets in";
    case Step::driving: return "On its way, " + fixed(left(), 0) + " m";
    case Step::helping: return medic.describe();
    case Step::leaving: return treated() ? "The ambulance drives off" : "The medics can't get to you";
    case Step::gone: return "The ambulance is gone";
    case Step::failed: return why;
    }
    return {};
}

}
