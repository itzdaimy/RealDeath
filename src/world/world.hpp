#pragma once

#include "game/natives.hpp"

#include <cstdint>
#include <vector>

namespace realdeath {

using vise::NativeHandle;
using vise::Vec3;

float distance(Vec3 a, Vec3 b);
float flat_distance(Vec3 a, Vec3 b);
float heading_to(Vec3 from, Vec3 to);
Vec3 beside(Vec3 from, float heading, float right, float forward, float up = 0);

class World {
public:
    enum class Kind : std::uint8_t { person, vehicle };
    using Id = std::uint32_t;

    explicit World(vise::Host host) : game(host), host(host) {}

    void tick(std::uint64_t now);
    Id spawn(Kind kind, std::uint64_t model, Vec3 position, float heading, std::uint64_t now);
    NativeHandle entity(Id id) const;
    bool waiting(Id id) const;
    void remove(Id id);
    void remove_everything();
    void leave_to_game(Id id);
    void leave_now();
    bool empty() const { return things.empty(); }
    void log(const std::string& message) const;

    NativeHandle player() const;
    NativeHandle vehicle() const;
    Vec3 position(NativeHandle entity) const;
    float heading(NativeHandle entity) const;
    float speed(NativeHandle entity) const;
    std::uint64_t model(NativeHandle entity) const;
    bool in_view(NativeHandle entity) const;
    bool dead(NativeHandle entity) const;

    const Game game;
    const vise::Host host;

private:
    enum class Phase : std::uint8_t { loading, coming, here, leaving, checking, gone };

    struct Thing {
        Id id = 0;
        Kind kind = Kind::person;
        std::uint64_t model = 0;
        Vec3 position;
        float heading = 0;
        Phase phase = Phase::loading;
        std::uint64_t since = 0;
        std::uint64_t next_try = 0;
        std::uint32_t request = 0;
        int tries = 0;
        NativeHandle entity;
        bool unwanted = false;
        bool model_held = true;
    };

    void step(Thing& thing, std::uint64_t now);
    void give_up(Thing& thing) const;
    void release_model(Thing& thing) const;
    static bool deferred(const Thing& thing) { return (thing.kind == Kind::vehicle) == (thing.tries % 2 == 1); }
    void take_out(const Thing& thing) const;
    bool still_there(const Thing& thing) const;
    bool occupied(NativeHandle vehicle) const;
    const Thing* find(Id id) const;

    std::vector<Thing> things;
    Id last_id = 0;
};

}
