#include "trials/trial.hpp"
#include "game/text.hpp"

namespace realdeath {

namespace {

Knob look_knob(const TestStage& stage)
{
    return {"Clothes", std::string(look_names[static_cast<std::size_t>(stage.look)])};
}

Knob care_knob(const TestStage& stage)
{
    return {"Treating", std::string(cares[stage.care].name)};
}

class MedicTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Medics"; }
    std::string_view steps() const override
    {
        return "Stand still in an open spot. A medic appears, walks to you, treats you and walks back. Pick the clothes and the pose that look best.";
    }
    void start(std::uint64_t now) override
    {
        const auto me = world.player();
        const auto here = world.position(me);
        const auto wanted = beside(here, world.heading(me), 3, 12);
        const auto place = vise::game::Pathfind(world.host).safe_ped_coord(wanted).value_or(wanted);
        medic.call(woman ? female_medic : male_medic, stage.look, place, heading_to(place, here), now);
    }
    std::string update(std::uint64_t now) override
    {
        medic.update(now);
        if (medic.step() == Medic::Step::ready)
            medic.help(world.player(), cares[stage.care], 0, now);
        return medic.describe();
    }
    std::string goal() const override
    {
        switch (medic.step()) {
        case Medic::Step::done: return "Were the clothes, the walk and the pose right? Press F6";
        case Medic::Step::failed: return "That didn't work. Press F6 and try something else";
        default: return "Stand still and look at the medic";
        }
    }
    void stop() override { medic.dismiss(); }
    std::vector<Knob> knobs() const override { return {{"Medic", woman ? "Woman" : "Man"}, look_knob(stage), care_knob(stage)}; }
    void turn(std::size_t knob, int by) override
    {
        switch (knob) {
        case 0: woman = !woman; break;
        case 1: cycle(stage.look, look_names.size(), by); break;
        default: cycle(stage.care, cares.size(), by); break;
        }
    }

private:
    Medic medic{world};
    bool woman = false;
};

class AmbulanceTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Ambulance"; }
    std::string_view steps() const override
    {
        return "Stand still next to a road. An ambulance comes to you with its siren on. Two medics get out, treat you and get in, and it drives off.";
    }
    void start(std::uint64_t now) override
    {
        ambulance.call(world.player(), {paints[paint], stage.look, distances[away]}, now);
    }
    std::string update(std::uint64_t now) override
    {
        ambulance.update(now);
        return ambulance.describe();
    }
    std::string goal() const override
    {
        switch (ambulance.step()) {
        case Ambulance::Step::helping: return "Stand still, the medics come to you";
        case Ambulance::Step::leaving: return "Watch it drive off, or walk away yourself";
        case Ambulance::Step::gone: return "Is everything gone? Press F6";
        case Ambulance::Step::failed: return "That didn't work. Press F6 and try again somewhere else";
        default: return "Wait here for the ambulance";
        }
    }
    void stop() override { ambulance.dismiss(); }
    std::vector<Knob> knobs() const override
    {
        return {{"Paint", std::string(paints[paint].name)}, {"From", fixed(distances[away], 0) + " m"}, look_knob(stage)};
    }
    void turn(std::size_t knob, int by) override
    {
        switch (knob) {
        case 0: cycle(paint, paints.size(), by); break;
        case 1: cycle(away, distances.size(), by); break;
        default: cycle(stage.look, look_names.size(), by); break;
        }
    }

private:
    static constexpr std::array<float, 3> distances{60, 100, 200};

    Ambulance ambulance{world};
    std::size_t paint = 0;
    std::size_t away = 1;
};

}

std::unique_ptr<Trial> medic_trial(TestStage& stage)
{
    return std::make_unique<MedicTrial>(stage);
}

std::unique_ptr<Trial> ambulance_trial(TestStage& stage)
{
    return std::make_unique<AmbulanceTrial>(stage);
}

}
