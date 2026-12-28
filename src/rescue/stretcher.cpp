#include "rescue/stretcher.hpp"
#include "game/text.hpp"
#include "input/buttons.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr float pi = std::numbers::pi_v<float>;
constexpr std::string_view gurney = "prop_am_gurney_01a";
constexpr Bounds usual_gurney{{-0.35f, -1, 0}, {0.35f, 1, 1}};
constexpr Bounds usual_car{{-1.1f, -3, -0.9f}, {1.1f, 3, 1.6f}};
constexpr float widest_car = 1.6f;
constexpr float shoulders = 0.22f, usual_bar = 0.95f, lowest_bar = 0.6f, highest_bar = 1.3f;
constexpr float standing = 1, usual_mattress = 0.8f;
constexpr float half_your_back = 0.12f, left_behind = 0.4f, upright = 1;
constexpr float next_to_you = 1.5f, beside_gurney = 0.95f;
constexpr float off_the_door = 0.3f, room_at_door = 0.9f;
constexpr int whole_body = -1, left_arm = 3, right_arm = 4, left_hand = 18905, right_hand = 57005;
constexpr int blink = 250, picture_back = 500, long_fade = 800;
constexpr std::uint64_t darkest_wait = 1'500, settle_time = 700;
constexpr std::uint64_t fetch_time = 20'000, longest_push = 30'000;
constexpr float time_per_metre = 400;

}

void Stretcher::enter(Step next, std::uint64_t now)
{
    at = next;
    since = now;
    next_look = 0;
}

void Stretcher::start(const Crew& with, NativeHandle patient, const Fit& wanted, std::uint64_t now)
{
    stop();
    latest = now;
    crew = with;
    fit = wanted;
    person = patient;
    skip.reset();
    stops.clear();
    measured = hurried = put_back = by_mod = false;
    bar_in = 0;
    bar_up = usual_bar;
    size = usual_gurney;
    mattress = usual_mattress;
    measure();
    const auto place = world.position(person);
    way = way_out(place);
    crew.pusher->keep_treating(true);
    crew.helper->keep_treating(true);
    crew.pusher->go_to(at_door(crew.car.valid() ? room_at_door : 0), hurry, now);
    id = world.spawn(World::Kind::object, vise::game::model_hash64(gurney), at_door(room_at_door + reach), way.out - yaw, now);
    if (!id)
        return fail("the game refused the gurney", now);
    doors(true);
    time_limit = fetch_time;
    world.log("stretcher: called, " + fixed(flat_distance(way.door, place), 0) + " m from you");
    enter(Step::coming, now);
}

void Stretcher::measure()
{
    const float wide = size.high.x - size.low.x, deep = size.high.y - size.low.y;
    length = std::max(wide, deep);
    reach = length / 2 - bar_in + fit.arms;
    yaw = (wide > deep ? pi / 2 : 0) + fit.gurney_turn;
}

Stretcher::Way Stretcher::way_out(Vec3 patient_place) const
{
    if (!crew.car.valid()) {
        const auto place = world.position(crew.pusher->body());
        return {place, heading_to(place, patient_place)};
    }
    const auto place = world.position(crew.car);
    const float facing = world.heading(crew.car);
    const auto car = world.bounds(crew.car).value_or(usual_car);
    if (crew.from_behind)
        return {beside(place, facing, 0, car.low.y), facing + pi};
    const float side = std::sin(heading_to(place, patient_place) - facing) > 0 ? -1.f : 1.f;
    return {beside(place, facing, side * std::min(car.high.x, widest_car), 0), facing - side * pi / 2};
}

void Stretcher::doors(bool open) const
{
    if (!crew.car.valid())
        return;
    const auto& game = world.game;
    for (const int door : {2, 3}) {
        if (open)
            game.run(VEHICLE::SET_VEHICLE_DOOR_OPEN, crew.car, door, false, false);
        else
            game.run(VEHICLE::SET_VEHICLE_DOOR_SHUT, crew.car, door, false);
    }
}

void Stretcher::fail(const std::string& reason, std::uint64_t now)
{
    world.log("stretcher: " + reason);
    let_go();
    world.remove(std::exchange(id, 0));
    doors(false);
    crew.helper->keep_treating(false);
    crew.pusher->keep_treating(false);
    if (treated())
        crew.pusher->send_back(now);
    else
        crew.pusher->help(person, cares[1], -0.9f, now);
    if (crew.helper->treated())
        crew.helper->send_back(now);
    enter(Step::failed, now);
}

void Stretcher::grab()
{
    const auto& game = world.game;
    const auto prop = world.entity(id), pusher = crew.pusher->body();
    if (!std::exchange(measured, true)) {
        const auto found = world.bounds(prop);
        size = found.value_or(usual_gurney);
        measure();
        world.log("stretcher: " + fixed(size.high.x - size.low.x, 2) + " by " + fixed(size.high.y - size.low.y, 2) + " by " +
                  fixed(size.high.z - size.low.z, 2) + " m, from " + fixed(size.low.z, 2) + (found ? "" : ", a guess"));
    }
    const float up = game.read<float>(ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND, pusher, false).value_or(standing);
    const float hip = up > 0.7f && up < 1.3f ? up : standing;
    const auto middle = beside({}, yaw, (size.low.x + size.high.x) / 2, (size.low.y + size.high.y) / 2);
    offset = {-middle.x, reach - middle.y, -hip - size.low.z};
    game.run(ENTITY::SET_ENTITY_COLLISION, prop, false, false, false);
    game.run(ENTITY::FREEZE_ENTITY_POSITION, prop, true);
    holding = true;
    steering.start(world.position(pusher), world.heading(pusher), latest);
    steer();
}

void Stretcher::steer()
{
    const auto& game = world.game;
    const auto prop = world.entity(id), pusher = crew.pusher->body();
    if (!holding || !prop.valid() || !pusher.valid())
        return;
    steering.follow(world.position(pusher), world.heading(pusher), latest);
    const auto put = beside(steering.place(), steering.heading(), offset.x, offset.y, offset.z);
    game.run(ENTITY::SET_ENTITY_COORDS_NO_OFFSET, prop, put, false, false, false, 0.f);
    game.run(ENTITY::SET_ENTITY_HEADING, prop, steering.heading() + yaw);
}

void Stretcher::bring(std::uint64_t now)
{
    const auto place = world.position(person);
    const float away = flat_distance(place, way.door);
    world.game.run(ENTITY::SET_ENTITY_HEADING, crew.pusher->body(), way.out);
    grab();
    crew.pusher->go_to(beside(place, heading_to(place, way.door), next_to_you, reach), hurry, now);
    time_limit = fetch_time + static_cast<std::uint64_t>(away * time_per_metre);
    enter(Step::bringing, now);
}

Vec3 Stretcher::grip(float side) const
{
    return beside({}, -yaw, side - offset.x, fit.arms - offset.y, size.low.z + std::min(bar_up, size.high.z - size.low.z));
}

float Stretcher::hand_gap(int hand, float side) const
{
    const auto prop = world.entity(id);
    const auto spot = grip(side);
    const auto found = world.game.read<Vec3>(PED::GET_PED_BONE_COORDS, crew.pusher->body(), hand, Vec3{}).value_or(Vec3{});
    return distance(found, beside(world.position(prop), world.heading(prop), spot.x, spot.y, spot.z));
}

void Stretcher::hands() const
{
    if (!holding)
        return;
    for (const auto& [arm, side] : {std::pair{left_arm, -shoulders}, {right_arm, shoulders}})
        world.game.run(PED::SET_IK_TARGET, crew.pusher->body(), arm, world.entity(id), whole_body, grip(side), 0, 150, 150);
}

void Stretcher::park()
{
    const auto& game = world.game;
    const auto prop = world.entity(id);
    holding = false;
    game.run(ENTITY::FREEZE_ENTITY_POSITION, prop, false);
    game.run(ENTITY::SET_ENTITY_COLLISION, prop, true, true, false);
    const bool placed = game.read<bool>(OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY, prop, false, false).value_or(false);
    game.run(ENTITY::FREEZE_ENTITY_POSITION, prop, true);
    world.log("stretcher: here, " + fixed(flat_distance(world.position(prop), world.position(person)), 1) + " m from you, on the ground " + yes_no(placed));
}

Vec3 Stretcher::middle(float up) const
{
    const auto prop = world.entity(id);
    return beside(world.position(prop), world.heading(prop), (size.low.x + size.high.x) / 2, (size.low.y + size.high.y) / 2, up);
}

void Stretcher::feel_mattress()
{
    const auto top = middle(size.high.z + 0.5f), wheels = middle(size.low.z);
    const auto below = vise::game::World(world.host).raycast(top, wheels);
    const float found = below && below->hit ? below->coords.z - wheels.z : 0;
    const bool sane = found > 0.3f && found < 1.3f;
    mattress = sane ? found : std::min(usual_mattress, size.high.z - size.low.z);
    world.log("stretcher: mattress " + fixed(mattress, 2) + " m up" + (sane ? "" : ", a guess"));
}

void Stretcher::feel_bar()
{
    const vise::game::World ground(world.host);
    const auto wheels = middle(size.low.z);
    const float ahead = world.heading(world.entity(id)) - yaw;
    for (int i = 0; i < 16; ++i) {
        const float in = 0.02f + 0.03f * static_cast<float>(i);
        const auto from = beside(wheels, ahead, 0, in - length / 2, size.high.z - size.low.z + 0.3f);
        const auto below = ground.raycast(from, {from.x, from.y, wheels.z + lowest_bar});
        const float up = below && below->hit ? below->coords.z - wheels.z : 0;
        if (up < lowest_bar || up > highest_bar)
            continue;
        bar_in = in;
        bar_up = up;
        return world.log("stretcher: bar " + fixed(up, 2) + " m up, " + fixed(in, 2) + " m from the end");
    }
    world.log("stretcher: no bar felt, a guess");
}

void Stretcher::carry(Down& body, std::uint64_t now)
{
    if (!ready())
        return;
    down = &body;
    fade.out(blink);
    enter(Step::darkening, now);
}

Vec3 Stretcher::on_gurney() const
{
    const Vec3 mid{(size.low.x + size.high.x) / 2, (size.low.y + size.high.y) / 2, size.low.z + mattress + half_your_back + fit.height};
    return beside(mid, pi - yaw, 0, fit.along);
}

Vec3 Stretcher::body_spot() const
{
    const auto prop = world.entity(id);
    const auto spot = on_gurney();
    return beside(world.position(prop), world.heading(prop), spot.x, spot.y, spot.z);
}

void Stretcher::keep_body() const
{
    const auto& game = world.game;
    const auto prop = world.entity(id);
    if (!lying || !prop.valid())
        return;
    const float lean = fit.face_up ? pi / 2 : -pi / 2;
    if (!by_mod) {
        game.run(ENTITY::ATTACH_ENTITY_TO_ENTITY, person, prop, whole_body, on_gurney(), Vec3{lean, 0, head_way}, false, false, false, true, 2);
        return;
    }
    game.run(ENTITY::SET_ENTITY_COORDS_NO_OFFSET, person, body_spot(), false, false, false, 0.f);
    game.run(ENTITY::SET_ENTITY_ROTATION, person, Vec3{lean, 0, world.heading(prop) + head_way}, 2, false);
}

void Stretcher::hold_by_mod()
{
    by_mod = true;
    world.game.run(ENTITY::DETACH_ENTITY, person, false, false);
    world.game.run(ENTITY::FREEZE_ENTITY_POSITION, person, true);
    keep_body();
}

void Stretcher::look(std::uint64_t now)
{
    if (now < next_look)
        return;
    next_look = now + 1'000;
    const auto& game = world.game;
    const float off = distance(world.position(person), body_spot());
    const bool attached = game.read<bool>(ENTITY::IS_ENTITY_ATTACHED, person).value_or(false);
    const float lean = game.read<Vec3>(ENTITY::GET_ENTITY_ROTATION, person, 2).value_or(Vec3{}).x;
    if (REALDEATH_DEV)
        world.log("stretcher: you're " + fixed(off, 2) + " m from your place, attached " + yes_no(attached) + ", leaning " + fixed(lean * 180 / pi, 0) +
                  " degrees, " + steering.turned() + ", hands " + fixed(hand_gap(left_hand, -shoulders), 2) + " and " +
                  fixed(hand_gap(right_hand, shoulders), 2) + " m from the bar");
    if (by_mod)
        return;
    if (!attached && !std::exchange(put_back, true)) {
        world.log("stretcher: you came off, put back");
        keep_body();
    } else if (!attached || off > left_behind || std::abs(lean) < upright) {
        world.log("stretcher: that doesn't hold you, the mod moves you now");
        hold_by_mod();
    }
}

void Stretcher::lay_down(std::uint64_t now)
{
    const auto& game = world.game;
    feel_mattress();
    feel_bar();
    measure();
    const auto start = middle();
    const float push_from = reach + length / 2 + off_the_door;
    if (crew.from_behind) {
        const auto car = world.position(crew.car);
        const float facing = world.heading(crew.car), angle = heading_to(car, start) - facing;
        const float away = flat_distance(car, start), ahead = std::cos(angle) * away, side = std::sin(angle) > 0 ? -1.f : 1.f;
        const auto bounds = world.bounds(crew.car).value_or(usual_car);
        if (ahead > bounds.low.y)
            stops.push_back(beside(car, facing, side * (std::min(bounds.high.x, widest_car) + next_to_you), bounds.low.y - push_from - 1));
    }
    stops.push_back(at_door(push_from));

    down->let_go(world);
    game.run(ENTITY::SET_ENTITY_INVINCIBLE, person, true);
    game.run(PED::SET_PED_CAN_RAGDOLL, person, false);
    game.run(TASK::CLEAR_PED_TASKS_IMMEDIATELY, person, false, false);

    const float ahead = heading_to(start, stops.front());
    const auto behind = beside(start, ahead, 0, -reach), next = beside(start, ahead, beside_gurney, 0);
    crew.pusher->put_at({behind.x, behind.y, world.position(crew.pusher->body()).z}, ahead, now);
    crew.helper->put_at({next.x, next.y, world.position(crew.helper->body()).z}, ahead, now);
    grab();
    game.run(ENTITY::SET_ENTITY_COLLISION, person, false, false, false);
    game.run(PED::SET_PED_CAN_HEAD_IK, person, false);
    game.run(PED::SET_PED_CAN_PLAY_AMBIENT_ANIMS, person, false);
    game.run(ENTITY::FREEZE_ENTITY_POSITION, person, by_mod);
    lying = true;
    head_way = (fit.face_up ? 0 : pi) - yaw + fit.body_turn;
    keep_body();
    enter(Step::settling, now);
}

void Stretcher::next_stop(std::uint64_t now)
{
    const auto goal = stops.front();
    const float ahead = heading_to(world.position(crew.pusher->body()), goal);
    crew.pusher->go_to(goal, stroll, now);
    crew.helper->go_to(beside(goal, ahead, beside_gurney, reach), stroll, now);
}

void Stretcher::push(std::uint64_t now)
{
    const auto leave = [&](const std::string& why) {
        world.log("stretcher: pushed for " + seconds(now - since) + why);
        fade.out(hurried ? long_fade : blink);
        enter(Step::loading, now);
    };
    if (hurried)
        return leave(", skipped");
    if (now - since > longest_push)
        return leave(", took too long, " + fixed(flat_distance(world.position(person), way.door), 0) + " m away");
    look(now);
    if (crew.pusher->step() != Medic::Step::there)
        return;
    stops.erase(stops.begin());
    if (stops.empty())
        return leave("");
    next_stop(now);
}

void Stretcher::let_go()
{
    if (!std::exchange(lying, false) || world.player() != person)
        return;
    const auto& game = world.game;
    if (game.read<bool>(ENTITY::IS_ENTITY_ATTACHED, person).value_or(false))
        game.run(ENTITY::DETACH_ENTITY, person, false, true);
    game.run(ENTITY::SET_ENTITY_ROTATION, person, Vec3{0, 0, way.out + pi}, 2, false);
    game.run(ENTITY::FREEZE_ENTITY_POSITION, person, false);
    game.run(PED::SET_PED_CAN_HEAD_IK, person, true);
    game.run(PED::SET_PED_CAN_PLAY_AMBIENT_ANIMS, person, true);
    game.run(ENTITY::SET_ENTITY_COLLISION, person, true, true, false);
    game.run(TASK::CLEAR_PED_TASKS_IMMEDIATELY, person, false, false);
    game.run(PED::SET_PED_CAN_RAGDOLL, person, true);
    game.run(ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY, person, false);
}

void Stretcher::update(bool skip_held, std::uint64_t now)
{
    latest = now;
    if (at == Step::away || at == Step::over || at == Step::failed)
        return;
    if (world.player() != person) {
        world.log("stretcher: stopped, the player changed");
        return stop();
    }
    const auto passed = now - since;
    const bool gone = !world.entity(id).valid() && !world.waiting(id);
    const bool nobody = !crew.pusher->body().valid();
    if (carrying())
        block_everything(world.game);
    if (gone || nobody) {
        const std::string reason = gone ? "the gurney is gone" : "nobody to push it";
        if (!carrying())
            return fail(reason, now);
        if (at != Step::loading) {
            world.log("stretcher: " + reason);
            fade.out(blink);
            enter(Step::loading, now);
        }
    }
    steer();
    hands();
    if (by_mod)
        keep_body();
    if (at > Step::darkening && at < Step::loading)
        hurried |= skip.update(skip_held, now);

    switch (at) {
    case Step::coming:
        if (passed > time_limit)
            return fail("nobody got to the gurney", now);
        if (crew.pusher->step() != Medic::Step::there || !world.entity(id).valid())
            return;
        return bring(now);
    case Step::bringing:
        if (passed > time_limit)
            return fail("the gurney can't get to you", now);
        if (crew.pusher->step() != Medic::Step::there)
            return;
        park();
        if (!treated())
            crew.pusher->help(person, cares[1], 0, now);
        return enter(Step::waiting, now);
    case Step::darkening:
        if (fade.black() || passed > darkest_wait)
            lay_down(now);
        return;
    case Step::settling:
        if (passed < settle_time)
            return;
        world.log(std::string("stretcher: you're on it, ") + (world.lucia() ? "Lucia" : "Jason"));
        fade.in(picture_back);
        grab();
        next_stop(now);
        return enter(Step::pushing, now);
    case Step::pushing: return push(now);
    case Step::loading:
        if (!fade.black() && passed < darkest_wait)
            return;
        let_go();
        holding = false;
        world.remove(std::exchange(id, 0));
        doors(false);
        return enter(Step::over, now);
    default: return;
    }
}

void Stretcher::stop()
{
    if (at == Step::away)
        return;
    const bool carried = carrying() || over();
    if (at != Step::over && at != Step::failed) {
        let_go();
        world.remove(std::exchange(id, 0));
        doors(false);
        crew.pusher->send_back(latest);
        crew.helper->send_back(latest);
    }
    if (carried) {
        if (world.player() == person)
            world.game.run(ENTITY::SET_ENTITY_INVINCIBLE, person, false);
        fade.in(picture_back);
    }
    holding = false;
    at = Step::away;
}

std::string Stretcher::describe() const
{
    switch (at) {
    case Step::away: return "No gurney";
    case Step::coming: return "A medic gets the gurney";
    case Step::bringing: return "The gurney comes to you";
    case Step::waiting: return "The gurney is next to you";
    case Step::darkening:
    case Step::settling: return "You're lifted onto it";
    case Step::pushing: return "You're pushed to the door, " + fixed(flat_distance(world.position(person), way.door), 0) + " m";
    case Step::loading:
    case Step::over: return "You're at the door";
    case Step::failed: return "The gurney didn't work";
    }
    return {};
}

}
