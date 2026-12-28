#include "rescue/admission.hpp"
#include "game/text.hpp"
#include "input/buttons.hpp"
#include "rescue/death.hpp"

#include <numbers>
#include <utility>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr int to_black = 800, picture_back = 1'500;
constexpr float health_after = 0.5f;
constexpr float scene_size = 60;
constexpr float down_at_bed = -0.65f, straight_on = -0.1f;
constexpr std::uint32_t bare_hands = 0xA2719263;
constexpr std::uint64_t darkest_wait = 1'500;
constexpr std::uint64_t scene_time = 2'500, load_time = 8'000;
constexpr std::uint64_t settle_time = 1'200, lie_down_time = 3'000, lie_time = 6'000, rise_time = 3'000;
constexpr std::uint64_t quiet_time = 20'000;

}

std::optional<std::int32_t> interior_at(const World& world, Vec3 place)
{
    const auto found = world.game.read<std::int32_t>(INTERIOR::GET_INTERIOR_AT_COORDS, place);
    return found && *found && world.game.read<bool>(INTERIOR::IS_VALID_INTERIOR, *found).value_or(false) ? found : std::nullopt;
}

void Admission::enter(Step next, std::uint64_t now)
{
    at = next;
    since = now;
}

void Admission::start(const Order& wanted, std::uint64_t now)
{
    stop();
    order = wanted;
    person = world.player();
    lying_down = false;
    quiet_until = 0;
    truce.start(now);
    world.game.run(ENTITY::SET_ENTITY_INVINCIBLE, person, true);
    fade.out(to_black);
    enter(Step::darkening, now);
}

void Admission::load(const Spot& spot, std::uint64_t now)
{
    const auto& game = world.game;
    goal = spot;
    finish_loading();
    focused = true;
    game.run(STREAMING::SET_FOCUS_POS_AND_VEL, goal.place, Vec3{});
    const bool started = game.read<bool>(STREAMING::LOAD_SCENE_START_SPHERE, goal.place, scene_size, 0).value_or(false);
    world.log("hospital: loading " + fixed(goal.place.x, 1) + " " + fixed(goal.place.y, 1) + " " + fixed(goal.place.z, 1) + ", " +
              fixed(flat_distance(goal.place, world.position(person)), 0) + " m away, scene " + yes_no(started));
    enter(Step::loading, now);
}

bool Admission::loaded(std::uint64_t now)
{
    const auto& game = world.game;
    game.run(STREAMING::REQUEST_COLLISION_AT_COORD, goal.place);
    if (now - since < scene_time && !game.read<bool>(STREAMING::IS_LOAD_SCENE_LOADED).value_or(false))
        return false;
    if (goal.indoors && !interior) {
        interior = interior_at(world, goal.place);
        if (interior)
            game.run(INTERIOR::PIN_INTERIOR_IN_MEMORY, *interior);
    }
    return game.read<bool>(ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION, goal.place).value_or(false) &&
           (!goal.indoors || (interior && game.read<bool>(INTERIOR::IS_INTERIOR_READY, *interior).value_or(false)));
}

void Admission::arrive(std::uint64_t now)
{
    const auto& game = world.game;
    world.log("hospital: there after " + seconds(now - since) + (lying_down ? ", in bed" : ", at the door") + (world.lucia() ? ", Lucia" : ""));
    game.run(TASK::CLEAR_PED_TASKS_IMMEDIATELY, person, false, false);
    game.run(ENTITY::FREEZE_ENTITY_POSITION, person, true);
    game.run(ENTITY::SET_ENTITY_COORDS_NO_OFFSET, person, goal.place, false, false, false, 0.f);
    const float facing = goal.heading + (lying_down && world.lucia() ? std::numbers::pi_v<float> : 0.f);
    game.run(ENTITY::SET_ENTITY_HEADING, person, facing);
    game.run(WEAPON::SET_CURRENT_PED_WEAPON, person, bare_hands, true, 0, false, false, 0);
    set_health(world, person, health_after);
    if (lying_down)
        game.run(TASK::TASK_START_SCENARIO_IN_PLACE_HASH, person, order.rest.scenario, -1, false, std::uint32_t{0}, facing, false);
    enter(Step::settling, now);
}

void Admission::look_down() const
{
    constexpr float at_once = 0;
    world.game.run(CAMERA::_CAM_SET_GAMEPLAY_HEADING_AND_PITCH, goal.heading, lying_down ? down_at_bed : straight_on, at_once, false);
}

void Admission::finish_loading()
{
    if (std::exchange(focused, false)) {
        world.game.run(STREAMING::LOAD_SCENE_STOP);
        world.game.run(STREAMING::CLEAR_FOCUS);
    }
    if (interior)
        world.game.run(INTERIOR::UNPIN_INTERIOR, *std::exchange(interior, std::nullopt));
}

void Admission::let_go()
{
    if (world.player() == person) {
        world.game.run(ENTITY::FREEZE_ENTITY_POSITION, person, false);
        world.game.run(ENTITY::SET_ENTITY_INVINCIBLE, person, false);
    }
    finish_loading();
    fade.in(picture_back);
}

void Admission::update(std::uint64_t now)
{
    truce.update(now);
    if (quiet_until && now >= quiet_until && truce.on()) {
        world.log("hospital: people notice you again");
        truce.end();
    }
    if (!busy())
        return;
    if (world.player() != person) {
        world.log("hospital: stopped, the player changed");
        return stop();
    }
    const auto& game = world.game;
    const auto passed = now - since;
    block_everything(game);
    switch (at) {
    case Step::darkening:
        if (!fade.black() && passed < darkest_wait)
            return;
        lying_down = order.bed.has_value();
        return load(order.bed.value_or(order.door), now);
    case Step::loading:
        if (loaded(now))
            return arrive(now);
        if (passed < load_time)
            return;
        world.log("hospital: didn't load, interior " + (interior ? std::to_string(*interior) : std::string("none")));
        if (std::exchange(lying_down, false))
            return load(order.door, now);
        return arrive(now);
    case Step::settling:
        look_down();
        if (passed < (lying_down ? lie_down_time : settle_time))
            return;
        world.log("hospital: camera pitch " + fixed(game.read<Vec3>(CAMERA::GET_GAMEPLAY_CAM_ROT, 2).value_or(Vec3{}).x, 2));
        fade.in(picture_back);
        quiet_until = now + quiet_time;
        if (lying_down)
            return enter(Step::lying, now);
        game.run(ENTITY::FREEZE_ENTITY_POSITION, person, false);
        return enter(Step::rising, now);
    case Step::lying:
        if (passed < lie_time)
            return;
        game.run(ENTITY::FREEZE_ENTITY_POSITION, person, false);
        game.run(TASK::CLEAR_PED_TASKS, person, false, false);
        return enter(Step::rising, now);
    case Step::rising:
        if (passed < rise_time)
            return;
        let_go();
        world.log("hospital: up again");
        return enter(Step::done, now);
    default: return;
    }
}

void Admission::stop()
{
    if (busy()) {
        if (at == Step::lying || at == Step::settling)
            world.game.run(TASK::CLEAR_PED_TASKS, person, false, false);
        let_go();
    }
    truce.end();
    at = Step::away;
}

std::string Admission::describe() const
{
    switch (at) {
    case Step::away: return "Not started";
    case Step::darkening: return "Going black";
    case Step::loading: return lying_down ? "Loading the room" : "Loading the door";
    case Step::settling: return "You're put there";
    case Step::lying: return "You're in bed";
    case Step::rising: return "You get up";
    case Step::done: return lying_down ? "You woke up in bed" : "You woke up at the door";
    }
    return {};
}

}
