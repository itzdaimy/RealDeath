#include "trials/bench.hpp"
#include "game/files.hpp"

namespace realdeath {

Bench::Bench(TestStage& stage, Death& death, std::filesystem::path place, std::string version)
    : stage(stage), death(death), file(std::move(place)), version(std::move(version)), trials(all_trials(stage)), verdicts(trials.size())
{
    const auto text = read_file(file);
    for (const auto row : split(text, '\n')) {
        const auto parts = split(row, '|');
        for (std::size_t i = 0; i < trials.size() && parts.size() > 1; ++i)
            if (trials[i]->name() == parts[0])
                verdicts[i] = parts[1] == "right" ? Verdict::right : Verdict::wrong;
    }
}

bool Bench::start(std::size_t index, std::uint64_t now)
{
    stop();
    const auto& game = stage.world.game;
    if (const auto busy = game.named("VISE::_IS_MISSION_ACTIVE"); busy && game.read<bool>(busy).value_or(false)) {
        said = "Finish the mission first";
        return false;
    }
    if (!stage.world.player().valid() || stage.world.dead(stage.world.player())) {
        said = "Wait until you're alive again";
        return false;
    }
    current = index;
    std::string settings;
    for (const auto& knob : trials[index]->knobs())
        settings += ", " + knob.label + " " + knob.value;
    stage.world.log("test started: " + std::string(trials[index]->name()) + settings);
    death.forget();
    trials[index]->start(now);
    return true;
}

void Bench::judge(bool right)
{
    if (!current)
        return;
    const auto index = *current;
    verdicts[index] = right ? Verdict::right : Verdict::wrong;
    stage.world.log(std::string(trials[index]->name()) + (right ? " looks right: " : " looks wrong: ") + said);
    stop();
    save();
}

void Bench::stop()
{
    said.clear();
    objective.hide(stage.world);
    if (!current)
        return;
    trials[*current]->stop();
    current.reset();
}

void Bench::tick(std::uint64_t now)
{
    if (!current)
        return;
    said = trials[*current]->update(now);
    objective.show(stage.world, trials[*current]->goal(), now);
}

void Bench::save() const
{
    std::string text;
    for (std::size_t i = 0; i < trials.size(); ++i)
        if (verdicts[i] != Verdict::none)
            text += std::string(trials[i]->name()) + "|" + (verdicts[i] == Verdict::right ? "right" : "wrong") + "|" + version + "\n";
    write_file(file, text);
}

}
