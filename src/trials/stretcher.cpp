#include "trials/trial.hpp"
#include "game/text.hpp"
#include "rescue/admission.hpp"
#include "rescue/helicopter.hpp"
#include "rescue/ride.hpp"
#include "rescue/stretcher.hpp"

namespace realdeath {

namespace {

constexpr float quarter = 1.5708f;

class StretcherTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Stretcher"; }
    std::string_view steps() const override
    {
        return "Stand in an open, flat spot. You go down, a medic brings a gurney, and they push you on it. Start with two medics and change the settings until "
               "you lie right. Then try the ambulance next to a road, and the helicopter in a field.";
    }
    void start(std::uint64_t now) override
    {
        const auto me = world.player();
        home = {world.position(me), world.heading(me)};
        phase = Phase::waiting;
        body.start(world, Pose::relax, now);
        if (with == With::ambulance)
            ambulance.call(me, {paints[0], stage.look}, now);
        else if (with == With::helicopter)
            helicopter.call(me, {helicopter_paints[stage.paint], stage.look}, now);
        else
            bring_medics(now);
    }
    std::string update(std::uint64_t now) override
    {
        if (with == With::medics) {
            pusher.update(now);
            helper.update(now);
        } else {
            help().update(now);
        }
        body.update(world, now);
        stretcher.update(stage.skip_held, now);
        ride.update(false, now);
        admission.update(now);
        switch (phase) {
        case Phase::waiting:
            if (!arrived())
                return gave_up() ? failed() : waiting();
            begin(now);
            phase = Phase::carried;
            [[fallthrough]];
        case Phase::carried:
            if (stretcher.step() == Stretcher::Step::failed || stretcher.step() == Stretcher::Step::away)
                return failed();
            if (stretcher.ready() && treated())
                stretcher.carry(body, now);
            if (stretcher.over())
                hand_over(now);
            return stretcher.describe();
        case Phase::riding:
            if (ride.over()) {
                ride.finish();
                go_home(now);
            }
            return ride.describe(now);
        case Phase::back: return admission.describe();
        case Phase::failed: return stretcher.describe();
        }
        return {};
    }
    std::string goal() const override
    {
        switch (phase) {
        case Phase::waiting: return "Wait for the medics";
        case Phase::carried: return stretcher.carrying() ? "Look around. Do you lie right on the gurney?" : "Watch the gurney come to you";
        case Phase::riding: return "You ride along";
        case Phase::back: return admission.busy() ? "You're brought back" : "Did it look right? Press F6";
        case Phase::failed: return "That didn't work. Press F6 and try again somewhere else";
        }
        return {};
    }
    void stop() override
    {
        stretcher.stop();
        ride.stop();
        admission.stop();
        body.let_go(world);
        pusher.dismiss();
        helper.dismiss();
        ambulance.dismiss();
        helicopter.dismiss();
    }
    std::optional<float> bar() const override { return stretcher.carrying() ? std::optional(stretcher.bar()) : std::nullopt; }
    std::vector<Knob> knobs() const override
    {
        return {{"With", with == With::medics ? "Two medics" : with == With::ambulance ? "Ambulance" : "Helicopter"},
                {"Medic to the bar", fixed(arm_length(), 2) + " m"},
                {"Face", face_up ? "Up" : "Down"},
                {"Height", fixed(step(height, 0.05f), 2) + " m"},
                {"To your head", fixed(step(along, 0.1f), 1) + " m"},
                {"Turn you", std::to_string(turns * 90) + " degrees"},
                {"Turn the gurney", std::to_string(gurney_turns * 90) + " degrees"}};
    }
    void turn(std::size_t knob, int by) override
    {
        switch (knob) {
        case 0: cycle(with, 3, by); break;
        case 1: cycle(arms, 10, by); break;
        case 2: face_up = !face_up; break;
        case 3: cycle(height, 2 * middle + 1, by); break;
        case 4: cycle(along, 2 * middle + 1, by); break;
        case 5: cycle(turns, 4, by); break;
        default: cycle(gurney_turns, 4, by); break;
        }
    }

private:
    enum class With : std::uint8_t { medics, ambulance, helicopter };
    enum class Phase : std::uint8_t { waiting, carried, riding, back, failed };
    static constexpr std::size_t middle = 12;

    static float step(std::size_t value, float size) { return (static_cast<float>(value) - static_cast<float>(middle)) * size; }

    float arm_length() const { return 0.15f + 0.05f * static_cast<float>(arms); }

    Help& help()
    {
        if (with == With::helicopter)
            return helicopter;
        return ambulance;
    }

    void bring_medics(std::uint64_t now)
    {
        constexpr float away = 15;
        const auto call = [&](Medic& medic, std::uint64_t model, float side) {
            const auto wanted = beside(home.place, home.heading, side, away);
            const auto place = vise::game::Pathfind(world.host).safe_ped_coord(wanted).value_or(wanted);
            medic.call(model, stage.look, place, heading_to(place, home.place), now);
        };
        call(pusher, male_medic, 0);
        call(helper, female_medic, 2);
    }

    bool arrived()
    {
        return with == With::medics ? pusher.step() == Medic::Step::ready && helper.step() == Medic::Step::ready : help().here();
    }
    bool gave_up() { return with == With::medics ? pusher.finished() || helper.finished() : help().over(); }
    bool treated() { return with == With::medics ? pusher.treated() || helper.treated() : help().treated(); }
    std::string waiting() { return with == With::medics ? pusher.describe() : help().describe(); }
    std::string failed()
    {
        body.let_go(world);
        phase = Phase::failed;
        return stretcher.describe();
    }

    void begin(std::uint64_t now)
    {
        const auto me = world.player();
        const Stretcher::Fit fit{.face_up = face_up,
                                 .arms = arm_length(),
                                 .height = step(height, 0.05f),
                                 .along = step(along, 0.1f),
                                 .body_turn = static_cast<float>(turns) * quarter,
                                 .gurney_turn = static_cast<float>(gurney_turns) * quarter};
        if (with == With::medics)
            helper.help(me, cares[0], 0.9f, now);
        stretcher.start(with == With::medics ? Crew{{}, &pusher, &helper} : help().crew(), me, fit, now);
    }

    void hand_over(std::uint64_t now)
    {
        stretcher.finish();
        if (with == With::medics || stretcher.skipped())
            return go_home(now);
        ride.start(help(), body, {.length = 5'000}, now);
        phase = Phase::riding;
    }

    void go_home(std::uint64_t now)
    {
        admission.start({{}, home}, now);
        phase = Phase::back;
    }

    Fade fade{world};
    Down body;
    Medic pusher{world};
    Medic helper{world};
    Ambulance ambulance{world};
    Helicopter helicopter{world};
    Stretcher stretcher{world, fade};
    Ride ride{world, fade};
    Admission admission{world, fade};
    Spot home;
    With with = With::medics;
    Phase phase = Phase::waiting;
    std::size_t arms = 3;
    bool face_up = true;
    std::size_t height = middle;
    std::size_t along = middle;
    std::size_t turns = 0;
    std::size_t gurney_turns = 0;
};

}

std::unique_ptr<Trial> stretcher_trial(TestStage& stage)
{
    return std::make_unique<StretcherTrial>(stage);
}

}
