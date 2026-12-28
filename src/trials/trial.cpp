#include "trials/trial.hpp"
#include "game/text.hpp"

namespace realdeath {

Trials all_trials(TestStage& stage)
{
    Trials trials;
    for (const auto make : {stretcher_trial, watch_trial, revive_trial, down_trial, catch_trial, medic_trial, ambulance_trial, who_trial, paint_trial, helicopter_trial,
                            skip_trial, ride_trial, spots_trial, room_trial})
        trials.push_back(make(stage));
    return trials;
}

void Killer::start(bool by_itself, std::uint64_t now, std::uint64_t warning)
{
    at = by_itself ? now + warning : 0;
    tries = 0;
}

void Killer::update(const TestStage& stage, std::uint64_t now)
{
    if (!at || now < at || tries > 1 || stage.death.happened())
        return;
    die(stage.world, tries > 0);
    ++tries;
    at = now + 2'000;
}

std::string Killer::words(const TestStage& stage, std::uint64_t now) const
{
    if (stage.death.happened() || !at)
        return stage.death.story();
    if (now < at && !tries)
        return "You die in " + seconds(at - now);
    return tries > 1 && now >= at ? "You didn't die. Turn off god mode and start again" : "Dying";
}

}
