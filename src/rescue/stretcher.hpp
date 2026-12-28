#pragma once

#include "rescue/down.hpp"
#include "rescue/help.hpp"
#include "rescue/skip.hpp"
#include "rescue/steering.hpp"
#include "world/fade.hpp"

#include <string>
#include <vector>

namespace realdeath {

class Stretcher {
public:
    enum class Step : std::uint8_t { away, coming, bringing, waiting, darkening, settling, pushing, loading, over, failed };

    struct Fit {
        bool face_up = true;
        float arms = 0.3f;
        float height = 0;
        float along = 0;
        float body_turn = 0;
        float gurney_turn = 0;
    };

    Stretcher(World& world, Fade& fade) : world(world), fade(fade) {}

    void start(const Crew& with, NativeHandle patient, const Fit& wanted, std::uint64_t now);
    void carry(Down& body, std::uint64_t now);
    void update(bool skip_held, std::uint64_t now);
    void cut_short() { hurried = true; }
    void finish() { at = Step::away; }
    void stop();

    Step step() const { return at; }
    bool ready() const { return at == Step::waiting; }
    bool carrying() const { return at >= Step::darkening && at <= Step::loading; }
    bool over() const { return at == Step::over; }
    bool skipped() const { return hurried; }
    float bar() const { return skip.bar(); }
    std::string describe() const;

private:
    struct Way {
        Vec3 door;
        float out = 0;
    };

    void enter(Step next, std::uint64_t now);
    void fail(const std::string& reason, std::uint64_t now);
    void measure();
    void doors(bool open) const;
    Way way_out(Vec3 patient_place) const;
    Vec3 at_door(float away) const { return beside(way.door, way.out, 0, away); }
    Vec3 middle(float up = 0) const;
    void grab();
    void steer();
    void bring(std::uint64_t now);
    void park();
    void feel_mattress();
    void feel_bar();
    Vec3 grip(float side) const;
    void hands() const;
    float hand_gap(int hand, float side) const;
    void lay_down(std::uint64_t now);
    Vec3 on_gurney() const;
    Vec3 body_spot() const;
    void keep_body() const;
    void hold_by_mod();
    void look(std::uint64_t now);
    void next_stop(std::uint64_t now);
    void push(std::uint64_t now);
    void let_go();
    bool treated() const { return crew.pusher->treated() || crew.helper->treated(); }

    World& world;
    Fade& fade;
    Crew crew;
    Fit fit;
    NativeHandle person;
    Down* down = nullptr;
    Skip skip;
    World::Id id = 0;
    Bounds size;
    Way way;
    Vec3 offset;
    Steering steering;
    float yaw = 0;
    float length = 0;
    float reach = 0;
    float mattress = 0;
    float bar_in = 0;
    float bar_up = 0;
    float head_way = 0;
    std::vector<Vec3> stops;
    Step at = Step::away;
    std::uint64_t since = 0;
    std::uint64_t latest = 0;
    std::uint64_t next_look = 0;
    std::uint64_t time_limit = 0;
    bool measured = false;
    bool holding = false;
    bool lying = false;
    bool put_back = false;
    bool by_mod = false;
    bool hurried = false;
};

}
