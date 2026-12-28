#include "rescue/medic.hpp"
#include "game/text.hpp"

#include <utility>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr float beside_patient = 0.9f;
constexpr std::uint64_t treat_time = 6'000;
constexpr float time_per_metre = 400;
constexpr std::uint64_t dress_time = 6'000;

}

void Medic::enter(Step next, std::uint64_t now)
{
    at = next;
    since = now;
    next_walk = 0;
}

void Medic::fail(std::string reason)
{
    dismiss();
    why = std::move(reason);
    at = Step::failed;
    world.log("medic: " + why);
}

bool Medic::call(std::uint64_t kind, Look wanted, Vec3 place, float heading, std::uint64_t now, Seat ride)
{
    dismiss();
    why.clear();
    look = wanted;
    model = kind;
    home = place;
    car = ride.car;
    seat = ride.number;
    if (look == Look::passer_by) {
        const auto around = passers_by(world, world.position(world.player()), 150);
        if (around.empty() || !clothes.copy(world.game, around.front())) {
            fail("Nobody walks around here to borrow clothes from");
            return false;
        }
        model = world.model(around.front());
    }
    id = world.spawn(World::Kind::person, model, place, heading, now);
    if (!id) {
        fail("The game refused this medic");
        return false;
    }
    enter(Step::coming, now);
    return true;
}

void Medic::sit_in(NativeHandle vehicle, int where)
{
    car = vehicle;
    seat = where;
    world.game.run(PED::SET_PED_INTO_VEHICLE, body(), car, seat);
}

void Medic::board(int where, std::uint64_t now)
{
    if (!car.valid() || !body().valid())
        return;
    world.game.run(TASK::CLEAR_PED_TASKS_IMMEDIATELY, body(), false, false);
    sit_in(car, where);
    enter(Step::done, now);
}

void Medic::help(NativeHandle person, Care how, float side, std::uint64_t now)
{
    if (!body().valid())
        return;
    patient = person;
    care = how;
    turn = side;
    errand.reset();
    walk_time = 20'000 + static_cast<std::uint64_t>(flat_distance(world.position(body()), world.position(patient)) * time_per_metre);
    get_out(now);
}

void Medic::go_to(Vec3 place, float speed, std::uint64_t now)
{
    if (!body().valid())
        return;
    errand = place;
    pace = speed;
    world.game.run(TASK::CLEAR_PED_TASKS, body(), false, false);
    get_out(now);
}

void Medic::get_out(std::uint64_t now)
{
    if (!world.seated(body()))
        return enter(errand ? Step::going : Step::walking, now);
    world.game.run(TASK::TASK_LEAVE_ANY_VEHICLE, body(), 0, 0);
    enter(Step::leaving_car, now);
}

void Medic::put_at(Vec3 place, float heading, std::uint64_t now)
{
    const auto person = body();
    if (!person.valid())
        return;
    const auto& game = world.game;
    game.run(TASK::CLEAR_PED_TASKS_IMMEDIATELY, person, false, false);
    game.run(ENTITY::SET_ENTITY_COORDS_NO_OFFSET, person, place, false, false, false, 0.f);
    game.run(ENTITY::SET_ENTITY_HEADING, person, heading);
    game.run(ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY, person, false);
    enter(Step::there, now);
}

void Medic::send_back(std::uint64_t now)
{
    staying = false;
    if (body().valid() && (at == Step::treating || at == Step::going || at == Step::there))
        go_back(now);
}

void Medic::dress(std::uint64_t now)
{
    const auto& game = world.game;
    const auto person = body();
    const auto finish = [&](const std::string& how) {
        show(game, person);
        calm(world, person);
        world.log("medic: here, " + how);
        enter(Step::ready, now);
    };
    if (look == Look::as_made)
        return finish("as made, outfit " + hex(game.read<std::uint32_t>(PED::_GET_EQUIPPED_OUTFIT_FOR_PED, person).value_or(0)));
    if (look == Look::passer_by)
        return finish(std::string("clothes of someone else, worn ") + yes_no(clothes.put_on(game, person)));

    if (!uniform.valid()) {
        outfit = game.read<std::uint32_t>(PED::_GET_EQUIPPED_OUTFIT_FOR_PED, person).value_or(0);
        if (!outfit && now - since < 1'000)
            return;
        const auto ask = game.named("VISE::_REQUEST_MODEL_OUTFIT");
        uniform = ask && outfit ? game.read<NativeHandle>(ask, model, outfit).value_or(NativeHandle{}) : NativeHandle{};
        if (!uniform.valid())
            return finish("no uniform to load, outfit " + hex(outfit));
    }
    if (game.read<bool>(MISC::_HAS_OUTFIT_REQUEST_LOADED, uniform).value_or(false)) {
        const bool worn = game.read<bool>(INVENTORY::_APPLY_INVENTORY_ITEM_TO_PED, person, uniform, false).value_or(false);
        return finish("uniform " + hex(outfit) + " after " + seconds(now - since) + ", worn " + yes_no(worn));
    }
    if (now - since > dress_time)
        finish("the uniform " + hex(outfit) + " didn't load");
}

void Medic::head_for_patient()
{
    const auto place = world.position(patient);
    spot = beside(place, heading_to(place, world.position(body())) + turn, 0, beside_patient);
    walk_to(world, body(), spot, hurry);
}

void Medic::treat()
{
    const auto person = body();
    const float facing = heading_to(world.position(person), world.position(patient));
    world.game.run(TASK::CLEAR_PED_TASKS, person, false, false);
    world.game.run(ENTITY::SET_ENTITY_HEADING, person, facing);
    if (care.scenario)
        world.game.run(TASK::TASK_START_SCENARIO_IN_PLACE_HASH, person, care.scenario, -1, true, std::uint32_t{0}, facing, false);
    world.log("medic: treating, " + std::string(care.name) + ", " + fixed(distance(world.position(person), world.position(patient)), 1) + " m away");
}

void Medic::go_back(std::uint64_t now)
{
    const auto person = body();
    world.game.run(TASK::CLEAR_PED_TASKS, person, false, false);
    if (!car.valid())
        return enter(Step::returning, now);
    constexpr int patience = 10'000;
    world.game.run(TASK::TASK_ENTER_VEHICLE, person, car, patience, seat, hurry, 0);
    enter(Step::boarding, now);
}

void Medic::update(std::uint64_t now)
{
    const auto& game = world.game;
    if (at == Step::away || at == Step::done || at == Step::failed)
        return;
    const auto person = body();
    if (!person.valid()) {
        if (at != Step::coming || !world.waiting(id))
            fail(at == Step::coming ? "The medic didn't appear" : "The medic disappeared");
        return;
    }
    if (world.dead(person)) {
        leave_to_game();
        return fail("The medic died");
    }

    switch (at) {
    case Step::coming:
        if (car.valid())
            sit_in(car, seat);
        enter(Step::dressing, now);
        [[fallthrough]];
    case Step::dressing: return dress(now);
    case Step::leaving_car:
        if (!world.seated(person) && now - since > 500)
            return enter(errand ? Step::going : Step::walking, now);
        if (now - since > 8'000) {
            game.run(TASK::CLEAR_PED_TASKS_IMMEDIATELY, person, false, false);
            enter(errand ? Step::going : Step::walking, now);
        }
        return;
    case Step::walking:
        if (now >= next_walk) {
            next_walk = now + 4'000;
            head_for_patient();
        }
        if (flat_distance(world.position(person), spot) < 0.6f ||
            (flat_distance(world.position(person), world.position(patient)) < beside_patient + 0.9f && world.speed(person) < 0.3f)) {
            treat();
            enter(Step::treating, now);
        } else if (now - since > walk_time) {
            why = "The medic can't get to you";
            world.log("medic: can't get closer than " + fixed(flat_distance(world.position(person), world.position(patient)), 0) + " m");
            go_back(now);
        }
        return;
    case Step::treating:
        if (now - since > treat_time) {
            helped = true;
            if (!staying)
                go_back(now);
        }
        return;
    case Step::going: {
        const float left = flat_distance(world.position(person), *errand);
        if (left < 0.6f || (left < 1.8f && now - since > 1'000 && world.speed(person) < 0.3f))
            return enter(Step::there, now);
        if (now >= next_walk) {
            next_walk = now + 4'000;
            walk_to(world, person, *errand, pace);
        }
        return;
    }
    case Step::returning:
        if (now >= next_walk) {
            next_walk = now + 6'000;
            walk_to(world, person, home, stroll);
        }
        if (flat_distance(world.position(person), home) < 1.8f || now - since > walk_time)
            enter(Step::done, now);
        return;
    case Step::boarding:
        if (game.read<NativeHandle>(VEHICLE::GET_PED_IN_VEHICLE_SEAT, car, seat).value_or(NativeHandle{}) == person)
            return enter(Step::done, now);
        if (now - since > 14'000) {
            world.log("medic: put back in the car by hand");
            game.run(PED::SET_PED_INTO_VEHICLE, person, car, seat);
            enter(Step::done, now);
        }
        return;
    default: return;
    }
}

void Medic::let_clothes_go()
{
    clothes.release(world.game);
    if (uniform.valid())
        world.game.run(MISC::_RELEASE_OUTFIT_REQUEST, std::exchange(uniform, {}));
}

void Medic::dismiss()
{
    let_clothes_go();
    world.remove(id);
    id = 0;
    car = patient = {};
    outfit = 0;
    helped = staying = false;
    errand.reset();
    at = Step::away;
}

void Medic::leave_to_game()
{
    uniform = {};
    world.leave_to_game(id);
    dismiss();
}

std::string Medic::describe() const
{
    switch (at) {
    case Step::away: return "No medic";
    case Step::coming: return "The medic is being made";
    case Step::dressing: return "The medic is getting dressed";
    case Step::ready: return "The medic is ready";
    case Step::leaving_car: return "The medic gets out";
    case Step::walking: return "The medic comes to you, " + fixed(flat_distance(world.position(body()), world.position(patient)), 0) + " m";
    case Step::treating: return "The medic treats you";
    case Step::going: return "The medic walks, " + fixed(flat_distance(world.position(body()), *errand), 0) + " m to go";
    case Step::there: return "The medic is there";
    case Step::returning: return "The medic walks back";
    case Step::boarding: return "The medic gets in again";
    case Step::done: return "The medic is done";
    case Step::failed: return why;
    }
    return {};
}

}
