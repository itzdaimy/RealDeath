#include "trials/trial.hpp"
#include "game/text.hpp"
#include "rescue/helicopter.hpp"
#include "world/landing.hpp"
#include "world/roads.hpp"

namespace realdeath {

using namespace vise::natives;

namespace {

class WhoTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Who comes"; }
    std::string_view steps() const override
    {
        return "Walk or drive around. The panel says who would come if you died there. The mark on the map is where a helicopter lands.";
    }
    void start(std::uint64_t) override { next = 0; }
    std::string update(std::uint64_t now) override
    {
        if (now < next)
            return answer;
        next = now + 1'000;
        const auto here = world.position(world.player());
        const auto road = road_distance(world, here, remote_from_road);
        std::string problem;
        const auto spot = landing_spot(world, here, problem);
        if (spot)
            mark.show(world, *spot);
        else
            mark.hide(world);
        const auto landing = spot ? "Room to land " + fixed(flat_distance(*spot, here), 0) + " m from you." : "Nowhere to land: " + problem + ".";
        answer = (road ? "An ambulance, there is a road " + fixed(*road, 0) + " m away. " :
                  spot ? "A helicopter, no road within " + fixed(remote_from_road, 0) + " m. " :
                         std::string("An ambulance off the road. ")) +
                 landing;
        if (answer != logged)
            world.log("who comes: " + answer);
        logged = answer;
        return answer;
    }
    std::string goal() const override { return "Go to a field, then to a road, and see if it's right"; }
    void stop() override { mark.hide(world); }

private:
    Mark mark;
    std::uint64_t next = 0;
    std::string answer;
    std::string logged;
};

class PaintTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Helicopter paint"; }
    std::string_view steps() const override
    {
        return "Stand somewhere open. A helicopter in front of you goes through the 8 Swifts and the old Maverick, 4 seconds each. Press F6 at the best one, the Helicopter test uses it too.";
    }
    void start(std::uint64_t now) override
    {
        const auto me = world.player();
        facing = world.heading(me);
        place = beside(world.position(me), facing, 0, 14, 0.5f);
        bring(now);
    }
    std::string update(std::uint64_t now) override
    {
        if (next && now >= next) {
            const auto model = paint().model;
            cycle(stage.paint, helicopter_paints.size(), 1);
            next = 0;
            if (paint().model != model) {
                world.remove(id);
                bring(now);
            }
        }
        const auto car = world.entity(id);
        if (!car.valid())
            return world.waiting(id) ? "The helicopter is being made" : "The helicopter didn't appear";
        if (!next) {
            next = now + 4'000;
            world.game.run(VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY, car, false, 0, false);
            world.game.run(VEHICLE::_APPLY_VEHICLE_PRESET_BY_HASH, car, paint().preset);
            world.log("paint: " + std::string(paint().name));
        }
        return std::string(paint().name) + ", " + std::to_string(stage.paint + 1) + " of " + std::to_string(helicopter_paints.size());
    }
    std::string goal() const override { return "Press F6 when you see the best one"; }
    void stop() override
    {
        world.remove(id);
        id = 0;
    }
    std::vector<Knob> knobs() const override { return {{"Start at", std::string(paint().name)}}; }
    void turn(std::size_t, int by) override { cycle(stage.paint, helicopter_paints.size(), by); }

private:
    const Paint& paint() const { return helicopter_paints[stage.paint]; }
    void bring(std::uint64_t now)
    {
        next = 0;
        id = world.spawn(World::Kind::vehicle, vise::game::model_hash64(paint().model), place, facing + 1.57f, now);
    }

    World::Id id = 0;
    Vec3 place;
    float facing = 0;
    std::uint64_t next = 0;
};

class HelicopterTrial : public Trial {
public:
    using Trial::Trial;

    std::string_view name() const override { return "Helicopter"; }
    std::string_view steps() const override
    {
        return "Stand still in an open field. A helicopter flies to you and lands. Two medics get out, treat you and get in, and it flies off.";
    }
    void start(std::uint64_t now) override
    {
        helicopter.call(world.player(), {helicopter_paints[stage.paint], stage.look, distances[away], landing}, now);
    }
    std::string update(std::uint64_t now) override
    {
        helicopter.update(now);
        return helicopter.describe();
    }
    std::string goal() const override
    {
        switch (helicopter.step()) {
        case Helicopter::Step::helping: return "Stand still, the medics come to you";
        case Helicopter::Step::leaving: return "Watch it fly off";
        case Helicopter::Step::gone: return "Is everything gone? Press F6";
        case Helicopter::Step::failed: return "That didn't work. Press F6 and try again somewhere else";
        default: return "Wait here for the helicopter";
        }
    }
    void stop() override { helicopter.dismiss(); }
    std::vector<Knob> knobs() const override
    {
        return {{"Paint", std::string(helicopter_paints[stage.paint].name)},
                {"From", fixed(distances[away], 0) + " m"},
                {"Who lands it", std::string(landing_names[static_cast<std::size_t>(landing)])},
                {"Clothes", std::string(look_names[static_cast<std::size_t>(stage.look)])}};
    }
    void turn(std::size_t knob, int by) override
    {
        switch (knob) {
        case 0: cycle(stage.paint, helicopter_paints.size(), by); break;
        case 1: cycle(away, distances.size(), by); break;
        case 2: cycle(landing, landing_names.size(), by); break;
        default: cycle(stage.look, look_names.size(), by); break;
        }
    }

private:
    static constexpr std::array<float, 3> distances{150, 300, 500};

    Helicopter helicopter{world};
    std::size_t away = 1;
    Landing landing = Landing::by_pilot;
};

}

std::unique_ptr<Trial> who_trial(TestStage& stage)
{
    return std::make_unique<WhoTrial>(stage);
}

std::unique_ptr<Trial> paint_trial(TestStage& stage)
{
    return std::make_unique<PaintTrial>(stage);
}

std::unique_ptr<Trial> helicopter_trial(TestStage& stage)
{
    return std::make_unique<HelicopterTrial>(stage);
}

}
