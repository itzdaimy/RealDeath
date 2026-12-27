#pragma once

#include "rescue/down.hpp"
#include "rescue/help.hpp"
#include "rescue/skip.hpp"
#include "world/eyes.hpp"
#include "world/fade.hpp"

namespace realdeath {

class Ride {
public:
    enum class Step : std::uint8_t { away, darkening, boarding, seated, inside, leaving, over };

    struct Plan {
        int seat = 1;
        std::uint64_t length = 10'000;
        View view = View::by_game;
    };

    Ride(World& world, Fade& fade) : world(world), fade(fade), eyes(world) {}

    void start(Help& with, Down& body, const Plan& plan, std::uint64_t now);
    void update(bool skip_held, std::uint64_t now);
    void finish() { at = Step::away; }
    void cut_short() { hurry = true; }
    void stop();

    Step step() const { return at; }
    bool over() const { return at == Step::over; }
    float bar() const { return skip.bar(); }
    std::string describe(std::uint64_t now) const;

private:
    void enter(Step next, std::uint64_t now);

    World& world;
    Fade& fade;
    Eyes eyes;
    Help* help = nullptr;
    Down* down = nullptr;
    NativeHandle person;
    Plan plan;
    Skip skip;
    Step at = Step::away;
    std::uint64_t since = 0;
    bool looking = false;
    bool hurry = false;
};

}
