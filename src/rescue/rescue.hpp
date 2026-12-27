#pragma once

#include "rescue/ambulance.hpp"
#include "rescue/death.hpp"
#include "rescue/down.hpp"
#include "rescue/helicopter.hpp"
#include "rescue/skip.hpp"
#include "world/objective.hpp"
#include "world/prompt.hpp"

namespace realdeath {

class Rescue {
public:
    enum class Step : std::uint8_t { ready, reviving, down, rising, dying, left_alone };

    Rescue(World& world, const Death& death) : world(world), death(death), ambulance(world), helicopter(world) {}

    void update(bool skip_held, std::uint64_t now);
    void stop();

    Step phase() const { return at; }
    bool can_skip() const { return at == Step::down; }

private:
    void enter(Step next, std::uint64_t now);
    void begin(std::uint64_t now);
    bool call_help(std::uint64_t now);
    bool call_ambulance(std::uint64_t now);
    bool call_helicopter(std::uint64_t now);
    void bring_back(std::uint64_t now);
    void lie_down(std::uint64_t now);
    void wait_for_help(bool skip_held, std::uint64_t now);
    void give_up(const std::string& reason, std::uint64_t now);
    void leave_alone(bool on);
    void step(bool skip_held, std::uint64_t now);
    void talk(bool skip_held, std::uint64_t now);
    void tell(std::string words, std::uint64_t now);
    std::string why_not(NativeHandle me) const;

    World& world;
    const Death& death;
    Ambulance ambulance;
    Helicopter helicopter;
    Help* help = &ambulance;
    Down body;
    Skip skip;
    Objective objective;
    HoldPrompt prompt;
    Step at = Step::left_alone;
    std::uint64_t since = 0;
    std::uint64_t next_look = 0;
    std::string notice;
    std::uint64_t notice_until = 0;
    bool forced = false;
    bool had_ambulance = false;
    bool had_helicopter = false;
    NativeHandle protected_one;
};

}
