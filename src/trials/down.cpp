#include "trials/trial.hpp"
#include "game/text.hpp"

namespace realdeath {

namespace {

class DownTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Stay down"; }
    std::string_view steps() const override
    {
        return "You go down without dying and get up after 12 seconds. Pick the way that looks best. Try to move, and look around with the camera.";
    }
    void start(std::uint64_t now) override
    {
        finished = false;
        down.start(world, pose, now);
    }
    std::string update(std::uint64_t now) override
    {
        down.update(world, now);
        if (!finished && down.time(now) > 12'000) {
            down.get_up(world, 0.5f, now);
            finished = true;
        }
        const auto me = world.player();
        const bool limp = world.game.read<bool>(vise::natives::PED::IS_PED_RAGDOLL, me).value_or(false);
        return std::string("Ragdoll ") + yes_no(limp) + ", health " + fixed(health(world, me) * 100, 0) + "%";
    }
    std::string goal() const override
    {
        return finished ? "Did you get up normally? Press F6" : "Try to move. You should stay on the ground";
    }
    void stop() override { down.let_go(world); }
    std::vector<Knob> knobs() const override { return {{"Down", std::string(pose_names[static_cast<std::size_t>(pose)])}}; }
    void turn(std::size_t, int by) override { cycle(pose, pose_names.size(), by); }

private:
    Down down;
    Pose pose = Pose::relax;
    bool finished = false;
};

class SkipTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Skip"; }
    std::string_view steps() const override
    {
        return "You go down. Hold Backspace, or B or circle on a controller, for a second. Then you die for real and the game takes you to the hospital.";
    }
    void start(std::uint64_t now) override
    {
        phase = Phase::down;
        skip.reset();
        down.start(world, pose, now);
    }
    std::string update(std::uint64_t now) override
    {
        down.update(world, now);
        if (phase == Phase::down && skip.update(stage.skip_held, now)) {
            world.log("skip: held long enough");
            down.let_go(world);
            killer.start(true, now, 0);
            phase = Phase::skipped;
        }
        if (phase == Phase::skipped)
            killer.update(stage, now);
        if (phase == Phase::skipped && stage.death.back() && stage.death.taken_away())
            phase = Phase::back;
        return phase == Phase::down ? std::string("Button ") + (stage.skip_held ? "held" : "not held") : stage.death.story();
    }
    std::string goal() const override
    {
        switch (phase) {
        case Phase::down: return "Hold Backspace, B or circle to skip";
        case Phase::skipped: return "Skipped. Wait until you're back";
        case Phase::back: return "You're back. Press F6";
        }
        return {};
    }
    void stop() override { down.let_go(world); }
    std::optional<float> bar() const override { return phase == Phase::down ? std::optional(skip.bar()) : std::nullopt; }
    std::vector<Knob> knobs() const override { return {{"Down", std::string(pose_names[static_cast<std::size_t>(pose)])}}; }
    void turn(std::size_t, int by) override { cycle(pose, pose_names.size(), by); }

private:
    enum class Phase { down, skipped, back };

    Killer killer;
    Down down;
    Skip skip;
    Phase phase = Phase::down;
    Pose pose = Pose::relax;
};

}

std::unique_ptr<Trial> down_trial(TestStage& stage)
{
    return std::make_unique<DownTrial>(stage);
}

std::unique_ptr<Trial> skip_trial(TestStage& stage)
{
    return std::make_unique<SkipTrial>(stage);
}

}
