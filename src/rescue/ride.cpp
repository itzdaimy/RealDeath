#include "rescue/ride.hpp"
#include "game/text.hpp"
#include "input/buttons.hpp"

#include <utility>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr int blink = 250, picture_back = 500, long_fade = 800;
constexpr std::uint64_t darkest_wait = 1'500;
constexpr std::uint64_t stand_time = 200, seat_time = 500, look_time = 1'200;

}

void Ride::enter(Step next, std::uint64_t now)
{
    at = next;
    since = now;
}

void Ride::start(Help& with, Down& body, const Plan& wanted, std::uint64_t now)
{
    help = &with;
    down = &body;
    plan = wanted;
    person = world.player();
    looking = hurry = false;
    skip.reset();
    fade.out(blink);
    enter(Step::darkening, now);
}

void Ride::update(bool skip_held, std::uint64_t now)
{
    if (at == Step::away || at == Step::over)
        return;
    const auto& game = world.game;
    const auto passed = now - since;
    block_everything(game);
    eyes.update();
    switch (at) {
    case Step::darkening:
        if (!fade.black() && passed < darkest_wait)
            return;
        down->let_go(world);
        game.run(ENTITY::SET_ENTITY_INVINCIBLE, person, true);
        game.run(TASK::CLEAR_PED_TASKS_IMMEDIATELY, person, false, false);
        return enter(Step::boarding, now);
    case Step::boarding:
        if (passed < stand_time)
            return;
        if (help->take_along(person, plan.seat, now))
            return enter(Step::seated, now);
        world.log("ride: no place for you in the " + std::string(help->name()) + ", seat " + std::to_string(plan.seat));
        return enter(Step::over, now);
    case Step::seated:
        if (passed < seat_time)
            return;
        if (!world.seated(person)) {
            world.log("ride: you didn't get into seat " + std::to_string(plan.seat));
            return enter(Step::over, now);
        }
        if (!std::exchange(looking, true))
            return eyes.open(person, plan.view);
        if (!eyes.ready()) {
            if (passed < look_time)
                return;
            world.log("ride: the game doesn't go to first person");
            eyes.use_own();
        }
        world.log("ride: inside, seat " + std::to_string(plan.seat));
        fade.in(picture_back);
        return enter(Step::inside, now);
    case Step::inside: {
        const bool skipped = skip.update(skip_held, now) || hurry, out = !world.seated(person);
        if (passed < plan.length && !skipped && !out)
            return;
        world.log("ride: over after " + seconds(passed) + (skipped ? ", skipped" : out ? ", you're not inside anymore" : ""));
        fade.out(long_fade);
        return enter(Step::leaving, now);
    }
    case Step::leaving:
        if (!fade.black() && passed < darkest_wait)
            return;
        eyes.close();
        return enter(Step::over, now);
    default: return;
    }
}

void Ride::stop()
{
    eyes.close();
    if (at != Step::away) {
        if (at != Step::darkening && world.player() == person) {
            if (world.seated(person))
                world.game.run(TASK::CLEAR_PED_TASKS_IMMEDIATELY, person, false, false);
            world.game.run(ENTITY::SET_ENTITY_INVINCIBLE, person, false);
        }
        fade.in(picture_back);
    }
    at = Step::away;
}

std::string Ride::describe(std::uint64_t now) const
{
    switch (at) {
    case Step::away: return "No ride";
    case Step::darkening:
    case Step::boarding:
    case Step::seated: return "You're put inside";
    case Step::inside: return "In seat " + std::to_string(plan.seat) + ", " + seconds(now - since);
    case Step::leaving:
    case Step::over: return "The ride is over";
    }
    return {};
}

}
