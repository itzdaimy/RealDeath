#include "trials/trial.hpp"
#include "game/text.hpp"

#include <algorithm>

namespace realdeath {

namespace {

class WatchTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Watch"; }
    std::string_view steps() const override
    {
        return "Do this one first. You die and the mod only writes down what the game does. Touch nothing until you're back.";
    }
    void start(std::uint64_t now) override { killer.start(by_itself, now); }
    std::string update(std::uint64_t now) override
    {
        killer.update(stage, now);
        finished = stage.death.back() && stage.death.taken_away();
        return killer.words(stage, now);
    }
    std::string goal() const override
    {
        if (finished)
            return "Done. Press F6 and say if it looked like the normal game";
        return stage.death.happened() ? "Wait until you're back" : by_itself ? "Wait" : "Get yourself killed";
    }
    std::vector<Knob> knobs() const override { return {{"Dying", by_itself ? "By itself" : "I do it"}}; }
    void turn(std::size_t, int) override { by_itself = !by_itself; }

private:
    Killer killer;
    bool by_itself = true;
    bool finished = false;
};

class ReviveTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Revive"; }
    std::string_view steps() const override
    {
        return "You die, the mod revives you and keeps you down for 10 seconds. Try the ways until one works, then try how late it still works.";
    }
    void start(std::uint64_t now) override
    {
        killer.start(by_itself, now);
        phase = Phase::alive;
    }
    std::string update(std::uint64_t now) override
    {
        const auto& death = stage.death;
        killer.update(stage, now);
        down.update(world, now);
        const auto next = [&](Phase wanted) {
            phase = wanted;
            since = now;
        };
        switch (phase) {
        case Phase::alive:
            if (death.dead())
                next(Phase::dead);
            break;
        case Phase::dead:
            if (death.taken_away())
                next(Phase::too_late);
            else if (death.since(now) >= delays[delay]) {
                revive(world, way);
                next(Phase::reviving);
            }
            break;
        case Phase::reviving:
            if (!death.dead()) {
                set_health(world, world.player(), 0.5f);
                down.start(world, pose, now);
                next(Phase::down);
            } else if (now - since > 2'000) {
                world.log("revive: still dead after 2 seconds");
                next(Phase::nothing);
            }
            break;
        case Phase::down:
            if (death.taken_away())
                next(Phase::too_late);
            else if (now - since > 10'000) {
                down.get_up(world, 0.5f, now);
                next(Phase::up);
            }
            break;
        case Phase::up:
            if (death.taken_away())
                next(Phase::too_late);
            break;
        default: break;
        }
        return phase == Phase::down ? "Revived. Up again in " + seconds(10'000 - std::min<std::uint64_t>(10'000, now - since))
                                    : killer.words(stage, now);
    }
    std::string goal() const override
    {
        switch (phase) {
        case Phase::alive: return by_itself ? "Wait" : "Get yourself killed";
        case Phase::dead:
        case Phase::reviving: return "Wait";
        case Phase::down: return "Look if you stay on the ground, alive";
        case Phase::up: return "Walk around. If you're still here after 10 seconds, press F6: it looks right";
        case Phase::nothing: return "This way did nothing. Press F6 and try the next one";
        case Phase::too_late: return "The game took you to the hospital. Press F6: it looks wrong";
        }
        return {};
    }
    void stop() override { down.let_go(world); }
    std::vector<Knob> knobs() const override
    {
        return {{"Way", std::string(revival_names[static_cast<std::size_t>(way)])},
                {"After", seconds(delays[delay])},
                {"Down", std::string(pose_names[static_cast<std::size_t>(pose)])},
                {"Dying", by_itself ? "By itself" : "I do it"}};
    }
    void turn(std::size_t knob, int by) override
    {
        switch (knob) {
        case 0: cycle(way, revival_names.size(), by); break;
        case 1: cycle(delay, delays.size(), by); break;
        case 2: cycle(pose, pose_names.size(), by); break;
        default: by_itself = !by_itself; break;
        }
    }

private:
    enum class Phase { alive, dead, reviving, down, up, nothing, too_late };
    static constexpr std::array<std::uint64_t, 5> delays{0, 500, 1'000, 2'000, 4'000};

    Killer killer;
    Down down;
    Phase phase = Phase::alive;
    Revival way = Revival::resurrect;
    Pose pose = Pose::relax;
    std::size_t delay = 0;
    std::uint64_t since = 0;
    bool by_itself = true;
};

class CatchTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Catch"; }
    std::string_view steps() const override
    {
        return "Only if Revive never works. The mod catches you at low health, before you die. Let people shoot you, then try a fall or a crash.";
    }
    void start(std::uint64_t) override { phase = Phase::waiting; }
    std::string update(std::uint64_t now) override
    {
        down.update(world, now);
        const auto me = world.player();
        const float left = health(world, me);
        if (phase == Phase::waiting && stage.death.dead()) {
            phase = Phase::missed;
            world.log("catch: missed, you died");
        } else if (phase == Phase::waiting && left > 0 && left < limits[limit]) {
            world.log("catch: caught at " + fixed(left * 100, 0) + "%");
            down.start(world, pose, now);
            phase = Phase::down;
        } else if (phase == Phase::down && down.time(now) > 8'000) {
            down.get_up(world, 0.5f, now);
            phase = Phase::up;
        }
        return "Health " + fixed(left * 100, 0) + "%";
    }
    std::string goal() const override
    {
        switch (phase) {
        case Phase::waiting: return "Get yourself nearly killed";
        case Phase::down: return "Caught. Look if you stay down and alive";
        case Phase::up: return "Up again. Press F6 when you've seen enough";
        case Phase::missed: return "Too late, you died. Press F6: it looks wrong";
        }
        return {};
    }
    void stop() override { down.let_go(world); }
    std::vector<Knob> knobs() const override
    {
        return {{"Below", fixed(limits[limit] * 100, 0) + "%"}, {"Down", std::string(pose_names[static_cast<std::size_t>(pose)])}};
    }
    void turn(std::size_t knob, int by) override
    {
        if (knob == 0)
            cycle(limit, limits.size(), by);
        else
            cycle(pose, pose_names.size(), by);
    }

private:
    enum class Phase { waiting, down, up, missed };
    static constexpr std::array<float, 3> limits{0.25f, 0.4f, 0.6f};

    Down down;
    Phase phase = Phase::waiting;
    Pose pose = Pose::relax;
    std::size_t limit = 0;
};

}

std::unique_ptr<Trial> watch_trial(TestStage& stage)
{
    return std::make_unique<WatchTrial>(stage);
}

std::unique_ptr<Trial> revive_trial(TestStage& stage)
{
    return std::make_unique<ReviveTrial>(stage);
}

std::unique_ptr<Trial> catch_trial(TestStage& stage)
{
    return std::make_unique<CatchTrial>(stage);
}

}
