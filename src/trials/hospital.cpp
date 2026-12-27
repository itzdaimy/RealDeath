#include "trials/trial.hpp"
#include "game/text.hpp"
#include "rescue/helicopter.hpp"
#include "rescue/hospitals.hpp"
#include "rescue/ride.hpp"

namespace realdeath {

using namespace vise::natives;

namespace {

class SpotsTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Hospital spots"; }
    std::string_view steps() const override
    {
        return "Go to a hospital, for example with the teleport in VISE's menu. Climb on a bed with your face to the foot end, and hold Backspace, B or circle. "
               "Then do the same outside, in front of the entrance with your back to it. No bed? Set Spot to Door.";
    }
    void start(std::uint64_t) override
    {
        skip.reset();
        answer.clear();
    }
    std::string update(std::uint64_t now) override
    {
        const auto me = world.player();
        const Spot here{world.position(me), world.heading(me), interior_at(world, world.position(me)).has_value()};
        if (skip.update(stage.skip_held, now))
            save(here);
        const auto have = [&](bool which) { return std::string(stage.spots.find(hospitals[hospital].name, which) ? "saved" : "not saved"); };
        return answer + "Bed " + have(true) + ", door " + have(false) + ". You're " + (here.indoors ? "inside." : "outside, says the game.");
    }
    std::string goal() const override
    {
        return std::string(hospitals[hospital].name) + (bed ? ": climb on a bed and hold Backspace or B" : ": stand outside at the entrance and hold Backspace or B");
    }
    std::vector<Knob> knobs() const override { return {{"Hospital", std::string(hospitals[hospital].name)}, {"Spot", bed ? "Bed" : "Door"}}; }
    void turn(std::size_t knob, int by) override
    {
        if (knob == 0)
            cycle(hospital, hospitals.size(), by);
        else
            bed = !bed;
    }
    std::optional<float> bar() const override { return skip.bar(); }

private:
    void save(const Spot& here)
    {
        const auto room = world.game.read<std::uint32_t>(INTERIOR::GET_ROOM_KEY_FROM_ENTITY, world.player()).value_or(0);
        const HospitalSpot fresh{std::string(hospitals[hospital].name), bed, here};
        const bool written = stage.spots.save(fresh);
        world.log("spot: " + fresh.name() + " at " + fixed(here.place.x, 2) + " " + fixed(here.place.y, 2) + " " + fixed(here.place.z, 2) + ", heading " +
                  fixed(here.heading, 3) + ", interior " + std::to_string(interior_at(world, here.place).value_or(0)) + ", room " + hex(room) +
                  ", written " + yes_no(written));
        answer = written ? (bed ? "Got the bed. " : "Got the door. ") : "The file can't be written. ";
        bed = !bed;
    }

    Skip skip;
    std::size_t hospital = 0;
    bool bed = true;
    std::string answer;
};

class RoomTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Hospital room"; }
    std::string_view steps() const override
    {
        return "Do Hospital spots first. The screen goes black and you wake up at a spot you saved. Start it far away too. Try the poses, and use Turn and Height "
               "when you don't lie right on the bed.";
    }
    void start(std::uint64_t now) override
    {
        const auto& all = stage.spots.all();
        if (all.empty())
            return;
        const auto me = world.player();
        const auto& chosen = all[which % all.size()];
        Admission::Order order{{}, {world.position(me), world.heading(me)}, rests[rest]};
        if (const auto* door = stage.spots.find(chosen.hospital, false))
            order.door = door->spot;
        if (chosen.bed) {
            order.bed = chosen.spot;
            order.bed->place.z += height();
            order.bed->heading += static_cast<float>(turns) * quarter;
        }
        admission.start(order, now);
    }
    std::string update(std::uint64_t now) override
    {
        if (stage.spots.all().empty())
            return "No spots yet";
        admission.update(now);
        return admission.describe();
    }
    std::string goal() const override
    {
        if (stage.spots.all().empty())
            return "Save a spot with Hospital spots first";
        switch (admission.step()) {
        case Admission::Step::lying: return "Do you lie right on the bed?";
        case Admission::Step::rising: return "Do you get up normally?";
        case Admission::Step::done:
            return admission.left_alone() ? "People leave you alone for 20 seconds" : "They notice you again. Press F6";
        default: return "Wait until you wake up";
        }
    }
    void stop() override { admission.stop(); }
    std::vector<Knob> knobs() const override
    {
        const auto& all = stage.spots.all();
        return {{"Wake up at", all.empty() ? "No spots yet" : all[which % all.size()].name()},
                {"Pose", std::string(rests[rest].name)},
                {"Turn", std::to_string(turns * 90) + " degrees"},
                {"Height", fixed(height(), 1) + " m"}};
    }
    void turn(std::size_t knob, int by) override
    {
        switch (knob) {
        case 0:
            if (const auto count = stage.spots.all().size())
                cycle(which, count, by);
            break;
        case 1: cycle(rest, rests.size(), by); break;
        case 2: cycle(turns, 4, by); break;
        default: cycle(lift, 11, by); break;
        }
    }

private:
    static constexpr float quarter = 1.5708f;
    float height() const { return (static_cast<float>(lift) - 5) * 0.2f; }

    Fade fade{world};
    Admission admission{world, fade};
    std::size_t which = 0;
    std::size_t rest = 0;
    std::size_t turns = 2;
    std::size_t lift = 5;
};

class RideTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Ride"; }
    std::string_view steps() const override
    {
        return "Stand next to a road, or in an open field for the helicopter. You go down, the medics treat you and take you along. Then you're put back here. "
               "Try the seats until you sit in the back.";
    }
    void start(std::uint64_t now) override
    {
        const auto me = world.player();
        home = {world.position(me), world.heading(me)};
        phase = Phase::waiting;
        body.start(world, Pose::relax, now);
        if (flying)
            helicopter.call(me, {helicopter_paints[stage.paint], stage.look}, now);
        else
            ambulance.call(me, {paints[0], stage.look}, now);
    }
    std::string update(std::uint64_t now) override
    {
        auto& help = helper();
        help.update(now);
        body.update(world, now);
        ride.update(stage.skip_held, now);
        admission.update(now);
        switch (phase) {
        case Phase::waiting:
            if (help.treated()) {
                ride.start(help, body, {static_cast<int>(seat) + 1, lengths[length] * 1'000, view}, now);
                phase = Phase::riding;
            } else if (help.over()) {
                body.let_go(world);
                phase = Phase::failed;
            }
            return help.describe();
        case Phase::riding:
            if (!ride.over())
                return ride.describe(now);
            ride.finish();
            admission.start({{}, home}, now);
            phase = Phase::back;
            [[fallthrough]];
        case Phase::back: return admission.describe();
        case Phase::failed: return help.describe();
        }
        return {};
    }
    std::string goal() const override
    {
        switch (phase) {
        case Phase::waiting: return "Wait for the medics";
        case Phase::riding: return "Look around. Hold Backspace, B or circle to skip the ride";
        case Phase::back: return admission.busy() ? "You're brought back" : "Did you sit in the back? Press F6";
        case Phase::failed: return "That didn't work. Press F6 and try again somewhere else";
        }
        return {};
    }
    void stop() override
    {
        admission.stop();
        ride.stop();
        body.let_go(world);
        ambulance.dismiss();
        helicopter.dismiss();
    }
    std::optional<float> bar() const override { return ride.step() == Ride::Step::inside ? std::optional(ride.bar()) : std::nullopt; }
    std::vector<Knob> knobs() const override
    {
        return {{"With", flying ? "Helicopter" : "Ambulance"}, {"Seat", std::to_string(seat + 1)}, {"Ride", std::to_string(lengths[length]) + " s"},
                {"View", std::string(view_names[static_cast<std::size_t>(view)])}};
    }
    void turn(std::size_t knob, int by) override
    {
        switch (knob) {
        case 0: flying = !flying; break;
        case 1: cycle(seat, 5, by); break;
        case 2: cycle(length, lengths.size(), by); break;
        default: cycle(view, view_names.size(), by); break;
        }
    }

private:
    enum class Phase { waiting, riding, back, failed };
    static constexpr std::array<std::uint64_t, 4> lengths{5, 10, 15, 20};

    Help& helper()
    {
        if (flying)
            return helicopter;
        return ambulance;
    }

    Fade fade{world};
    Down body;
    Ambulance ambulance{world};
    Helicopter helicopter{world};
    Ride ride{world, fade};
    Admission admission{world, fade};
    Spot home;
    Phase phase = Phase::waiting;
    bool flying = false;
    std::size_t seat = 0;
    std::size_t length = 1;
    View view = View::by_game;
};

}

std::unique_ptr<Trial> spots_trial(TestStage& stage)
{
    return std::make_unique<SpotsTrial>(stage);
}

std::unique_ptr<Trial> room_trial(TestStage& stage)
{
    return std::make_unique<RoomTrial>(stage);
}

std::unique_ptr<Trial> ride_trial(TestStage& stage)
{
    return std::make_unique<RideTrial>(stage);
}

}
