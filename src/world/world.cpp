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
constexpr std::uint64_t check_time = 1'000;

const char* name(World::Kind kind)
{
    return kind == World::Kind::person ? "person" : kind == World::Kind::vehicle ? "vehicle" : "object";
}

std::optional<std::uint32_t> make(vise::Host host, World::Kind kind, std::uint64_t model, Vec3 place, float heading)
{
    switch (kind) {
    case World::Kind::person: return vise::spawn::create_ped_tracked(host, model, place, heading);
    case World::Kind::vehicle: return vise::spawn::create_vehicle_tracked(host, model, place, heading);
    case World::Kind::object: return vise::spawn::create_object_tracked(host, model, place, false);
    }
    return std::nullopt;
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
        thing.request = make(host, thing.kind, thing.model, thing.position, thing.heading).value_or(0);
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
        if (thing.kind == Kind::object)
            game.run(ENTITY::SET_ENTITY_HEADING, thing.entity, thing.heading);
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
        take_out(thing);
        thing.phase = Phase::checking;
        thing.since = now;
        if (!REALDEATH_DEV || thing.kind == Kind::object)
            give_up(thing);
        return;
    case Phase::checking:
        if (now - thing.since < check_time)
            return;
        log(std::string(name(thing.kind)) + (still_there(thing) ? " still there" : " gone"));
        return give_up(thing);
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
    const Stopwatch watch{*this, "removing something"};
    if (thing.kind == Kind::object)
        game.run(ENTITY::DETACH_ENTITY, thing.entity, true, false);
    game.run(ENTITY::SET_ENTITY_AS_MISSION_ENTITY, thing.entity, true, true);
    alignas(16) NativeHandle target = thing.entity;
    game.run(thing.kind == Kind::person    ? ENTITY::DELETE_ENTITY :
             thing.kind == Kind::vehicle ? VEHICLE::DELETE_VEHICLE :
                                           OBJECT::DELETE_OBJECT,
             &target);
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
        if (ours && !(thing.kind == Kind::vehicle && vehicle() == thing.entity))
            take_out(thing);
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

bool World::seated(NativeHandle person) const
{
    return game.read<bool>(PED::IS_PED_IN_ANY_VEHICLE, person, false, false, false).value_or(false);
}

int World::seats(NativeHandle car) const
{
    return game.read<std::int32_t>(VEHICLE::GET_VEHICLE_MODEL_NUMBER_OF_SEATS, model(car)).value_or(4);
}

std::optional<Bounds> World::bounds(NativeHandle entity) const
{
    vise::game::AlignedVec3 low{}, high{};
    if (!game.run(MISC::GET_MODEL_DIMENSIONS, model(entity), &low, &high))
        return std::nullopt;
    const Bounds size{low.to_vec3(), high.to_vec3()};
    const auto fits = [](float side) { return std::isfinite(side) && side > 0.05f && side < 40; };
    if (!fits(size.high.x - size.low.x) || !fits(size.high.y - size.low.y) || !fits(size.high.z - size.low.z))
        return std::nullopt;
    return size;
}

bool World::lucia() const
{
    return vise::game::Protagonist(host).is_lucia();
}

float World::behind_camera() const
{
    const auto camera = vise::game::Camera(host).cam_forward();
    return std::atan2(camera.x, -camera.y);
}

}
