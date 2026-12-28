#pragma once

#include "game/settings.hpp"
#include "rescue/admission.hpp"
#include "rescue/ambulance.hpp"
#include "rescue/death.hpp"
#include "rescue/down.hpp"
#include "rescue/helicopter.hpp"
#include "rescue/hospitals.hpp"
#include "rescue/ride.hpp"
#include "rescue/skip.hpp"
#include "rescue/stretcher.hpp"
#include "rescue/truce.hpp"
#include "world/objective.hpp"
#include "world/prompt.hpp"

namespace realdeath {

class Rescue {
public:
    enum class Step : std::uint8_t { ready, reviving, down, rising, carried, riding, waking, dying, left_alone };

    Rescue(World& world, const Death& death, const Settings& settings)
        : world(world), death(death), settings(settings), ambulance(world), helicopter(world)
    {
    }

    void update(bool skip_held, std::uint64_t now);
    void stop();

    Step phase() const { return at; }
    bool can_skip() const { return at == Step::down || at == Step::carried || at == Step::riding; }

private:
    void enter(Step next, std::uint64_t now);
    void begin(std::uint64_t now);
    bool call_help(std::uint64_t now);
    bool call_ambulance(std::uint64_t now);
    bool call_helicopter(std::uint64_t now);
    void bring_back(std::uint64_t now);
    void lie_down(std::uint64_t now);
    void wait_for_help(bool skip_held, std::uint64_t now);
    void help_arrived(std::uint64_t now);
    void take_along(std::uint64_t now);
    void lie_on_stretcher(std::uint64_t now);
    void ride_along(bool skip_held, std::uint64_t now);
    void wake_up(std::uint64_t now);
    void give_up(const std::string& reason, std::uint64_t now);
    void step(bool skip_held, std::uint64_t now);
    void talk(bool skip_held, std::uint64_t now);
    void tell(std::string words, std::uint64_t now);
    std::string why_not(NativeHandle me) const;

    World& world;
    const Death& death;
    const Settings& settings;
    Ambulance ambulance;
    Helicopter helicopter;
    Help* help = &ambulance;
    Down body;
    Fade fade{world};
    Stretcher stretcher{world, fade};
    Ride ride{world, fade};
    Admission admission{world, fade};
    Spot fallen;
    const Hospital* hospital = nullptr;
    Skip skip;
    Truce truce{world};
    Objective objective;
    HoldPrompt prompt;
    Step at = Step::left_alone;
    std::uint64_t since = 0;
    std::uint64_t next_look = 0;
    std::string notice;
    std::uint64_t notice_until = 0;
    bool forced = false;
    bool arrived = false;
    bool had_ambulance = false;
    bool had_helicopter = false;
};

}
