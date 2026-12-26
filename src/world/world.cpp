#include "world/world.hpp"
#include "game/text.hpp"

#include <vise_builtins.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ranges>
#include <string>
#include <utility>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr std::uint64_t load_time = 8'000;
constexpr std::uint64_t arrival_time = 10'000;
constexpr std::uint64_t late_arrival_time = 60'000;
constexpr std::uint64_t model_time = 3'000;
constexpr std::uint64_t deferred_time = 6'000;
constexpr int most_tries = 4;

const char* name(World::Kind kind)
{
    return kind == World::Kind::person ? "person" : "vehicle";
}

struct Stopwatch {
    const World& world;
    const char* what;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();

    ~Stopwatch()
    {
        const auto time = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        if (time > 15)
            world.log(std::string("slow: ") + what + " took " + std::to_string(time) + " ms");
    }
};

}

float distance(Vec3 a, Vec3 b)
{
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

float flat_distance(Vec3 a, Vec3 b)
{
    return std::hypot(a.x - b.x, a.y - b.y);
}

float heading_to(Vec3 from, Vec3 to)
{
    return std::atan2(from.x - to.x, to.y - from.y);
}

Vec3 beside(Vec3 from, float heading, float right, float forward, float up)
{
    const float sine = std::sin(heading), cosine = std::cos(heading);
    return {from.x + cosine * right - sine * forward, from.y + sine * right + cosine * forward, from.z + up};
}

void World::log(const std::string& message) const
{
    host.log(VISE_LOG_INFO, "RealDeath: " + message);
}

World::Id World::spawn(Kind kind, std::uint64_t model, Vec3 position, float heading, std::uint64_t now)
{
    if (!model || !game.read<bool>(STREAMING::IS_MODEL_VALID, model).value_or(false) || !game.run(STREAMING::REQUEST_MODEL, model)) {
        log(std::string("the game doesn't know this ") + name(kind));
        return 0;
    }
    Thing thing;
    thing.id = ++last_id;
    thing.kind = kind;
    thing.model = model;
    thing.position = position;
    thing.heading = heading;
    thing.since = now;
    things.push_back(thing);
    return thing.id;
}

void World::tick(std::uint64_t now)
{
    for (auto& thing : things | std::views::reverse)
        step(thing, now);
    std::erase_if(things, [](const Thing& thing) { return thing.phase == Phase::gone; });
}

void World::step(Thing& thing, std::uint64_t now)
{
    switch (thing.phase) {
    case Phase::loading:
        if (thing.unwanted || now - thing.since > load_time)
            return give_up(thing);
        if (!game.read<bool>(STREAMING::HAS_MODEL_LOADED, thing.model).value_or(false))
            return;
        thing.request = (thing.kind == Kind::person ? vise::spawn::create_ped_tracked(host, thing.model, thing.position, thing.heading)
                                                    : vise::spawn::create_vehicle_tracked(host, thing.model, thing.position, thing.heading))
                            .value_or(0);
        if (!thing.request)
            return;
        thing.phase = Phase::coming;
        thing.since = now;
        return;
    case Phase::coming: {
        const auto result = vise::spawn::create_result(host, thing.request);
        if (!result || result->status() == vise::spawn::TrackedState::failed || result->status() == vise::spawn::TrackedState::unknown ||
            now - thing.since > late_arrival_time) {
            log(std::string("a ") + name(thing.kind) + " didn't arrive");
            return give_up(thing);
        }
        if (!result->ready()) {
            thing.unwanted |= now - thing.since > arrival_time;
            return;
        }
        thing.entity = result->entity;
        (void)vise::spawn::create_release(host, std::exchange(thing.request, 0));
        game.run(ENTITY::SET_ENTITY_AS_MISSION_ENTITY, thing.entity, true, true);
        thing.phase = thing.unwanted ? Phase::leaving : Phase::here;
        thing.since = now;
        return;
    }
    case Phase::here:
        if (!game.exists(thing.entity))
            return give_up(thing);
        if (thing.model_held && now - thing.since > model_time)
            release_model(thing);
        return;
    case Phase::leaving:
        if (thing.kind == Kind::vehicle && (vehicle() == thing.entity || occupied(thing.entity)))
            return;
        ++thing.tries;
        take_out(thing);
        thing.phase = Phase::checking;
        thing.since = now;
        thing.next_try = now + 1000;
        return;
    case Phase::checking: {
        if (now < thing.next_try)
            return;
        const bool there = still_there(thing);
        if (there && deferred(thing) && now - thing.since < deferred_time) {
            thing.next_try = now + 1000;
            return;
        }
        log(std::string(name(thing.kind)) + (there ? " still there" : " gone") + " after try " + std::to_string(thing.tries) + ", " + seconds(now - thing.since));
        if (!there)
            return give_up(thing);
        thing.phase = Phase::leaving;
        if (thing.tries < most_tries)
            return;
        alignas(16) NativeHandle target = thing.entity;
        game.run(ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED, &target);
        return give_up(thing);
    }
    case Phase::gone:
        return;
    }
}

void World::give_up(Thing& thing) const
{
    if (thing.request)
        (void)vise::spawn::create_release(host, std::exchange(thing.request, 0));
    release_model(thing);
    thing.phase = Phase::gone;
}

void World::release_model(Thing& thing) const
{
    if (std::exchange(thing.model_held, false))
        game.run(STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED, thing.model);
}

void World::take_out(const Thing& thing) const
{
    const Stopwatch watch{*this, deferred(thing) ? "a deferred delete" : "a direct delete"};
    game.run(ENTITY::SET_ENTITY_AS_MISSION_ENTITY, thing.entity, true, true);
    if (deferred(thing)) {
        game.run(ENTITY::_DELETE_ENTITY_DEFERRED, thing.entity);
        return;
    }
    alignas(16) NativeHandle target = thing.entity;
    game.run(thing.kind == Kind::person ? ENTITY::DELETE_ENTITY : VEHICLE::DELETE_VEHICLE, &target);
}

bool World::still_there(const Thing& thing) const
{
    const Stopwatch watch{*this, "looking if it's gone"};
    const auto pool = thing.kind == Kind::person ? vise::pools::Kind::ped : vise::pools::Kind::vehicle;
    const int count = vise::pools::snapshot(host, pool).value_or(0);
    for (int i = 0; i < count; ++i)
        if (vise::pools::snapshot_at(host, pool, i) == thing.entity)
            return true;
    return false;
}

bool World::occupied(NativeHandle car) const
{
    constexpr int seats = 8;
    for (int seat = -1; seat < seats; ++seat)
        if (game.read<NativeHandle>(VEHICLE::GET_PED_IN_VEHICLE_SEAT, car, seat).value_or(NativeHandle{}).valid())
            return true;
    return false;
}

const World::Thing* World::find(Id id) const
{
    const auto found = std::ranges::find(things, id, &Thing::id);
    return found == things.end() ? nullptr : &*found;
}

NativeHandle World::entity(Id id) const
{
    const auto* thing = find(id);
    return thing && thing->phase == Phase::here ? thing->entity : NativeHandle{};
}

bool World::waiting(Id id) const
{
    const auto* thing = find(id);
    return thing && !thing->unwanted && thing->phase < Phase::here;
}

void World::remove(Id id)
{
    for (auto& thing : things)
        if (thing.id == id) {
            thing.unwanted = true;
            if (thing.phase == Phase::here)
                thing.phase = Phase::leaving;
        }
}

void World::leave_to_game(Id id)
{
    for (auto& thing : things)
        if (thing.id == id && thing.phase == Phase::here) {
            alignas(16) NativeHandle target = thing.entity;
            game.run(ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED, &target);
            give_up(thing);
        }
}

void World::remove_everything()
{
    for (const auto& thing : things)
        remove(thing.id);
}

void World::leave_now()
{
    for (auto& thing : things | std::views::reverse) {
        const bool ours = thing.phase == Phase::here || thing.phase == Phase::leaving;
        if (ours && !(thing.kind == Kind::vehicle && vehicle() == thing.entity)) {
            thing.tries = 1;
            take_out(thing);
        }
        give_up(thing);
    }
    things.clear();
}

NativeHandle World::player() const
{
    return game.read<NativeHandle>(PLAYER::PLAYER_PED_ID).value_or(NativeHandle{});
}

NativeHandle World::vehicle() const
{
    const auto person = player();
    return person.valid() ? game.read<NativeHandle>(PED::GET_VEHICLE_PED_IS_USING, person, false).value_or(NativeHandle{}) : NativeHandle{};
}

Vec3 World::position(NativeHandle entity) const
{
    return game.read<Vec3>(ENTITY::GET_ENTITY_COORDS, entity, true).value_or(Vec3{});
}

float World::heading(NativeHandle entity) const
{
    return game.read<float>(ENTITY::GET_ENTITY_HEADING, entity).value_or(0.f);
}

float World::speed(NativeHandle entity) const
{
    return game.read<float>(ENTITY::GET_ENTITY_SPEED, entity).value_or(0.f);
}

std::uint64_t World::model(NativeHandle entity) const
{
    return game.read<std::uint64_t>(ENTITY::GET_ENTITY_MODEL, entity).value_or(0);
}

bool World::in_view(NativeHandle entity) const
{
    return game.read<bool>(ENTITY::IS_ENTITY_ON_SCREEN, entity).value_or(false) &&
           !game.read<bool>(ENTITY::IS_ENTITY_OCCLUDED, entity).value_or(false);
}

bool World::dead(NativeHandle entity) const
{
    return game.read<bool>(ENTITY::IS_ENTITY_DEAD, entity).value_or(false);
}

}
