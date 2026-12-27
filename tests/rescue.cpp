#include "rescue/rescue.hpp"

#include <vise_builtins.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

using namespace realdeath;
using namespace vise::natives;

namespace {

constexpr std::uint64_t mission_native = 5, show_native = 6, clear_native = 7;

struct Body {
    std::uint64_t model = 0;
    Vec3 place;
    float heading = 0;
    std::optional<Vec3> goal;
    float pace = 0;
    std::uint64_t car = 0;
    int seat = 0;
    bool person = true;
};

struct FakeGame {
    std::map<std::uint64_t, Body> things{{1, {}}};
    std::map<std::uint32_t, std::uint64_t> requests;
    std::uint64_t next = 100;
    std::uint32_t last_request = 0;
    int health = 200;
    int outfits = 0;
    bool invincible = false;
    bool ragdoll = false;
    bool burning = false;
    int missed_revives = 0;
    bool siren = false;
    bool roads = true;
    std::optional<Vec3> only_road;
    bool field = false;
    bool hovers = false;
    std::optional<Vec3> hit;
    bool jammed = false;
    bool strays = false;
    bool movable = true;
    bool lanes_lead_away = false;
    bool mission = false;
    bool ignored = false;
    int stars = 0;
    int marks = 0;
    int walks = 0;
    std::string objective;
} fake;

std::optional<Vec3> road_within(float reach, Vec3 from)
{
    const auto road = fake.only_road.value_or(from);
    return fake.roads && flat_distance(road, from) <= reach ? std::optional(road) : std::nullopt;
}

void expect(bool good, const char* what)
{
    if (good)
        return;
    std::printf("failed: %s\n", what);
    std::exit(1);
}

Vec3 vector(const std::uint64_t* cells)
{
    Vec3 place;
    std::memcpy(&place, cells, sizeof(place));
    return place;
}

vise_status_t VISE_CALL resolve(void*, vise_str_view_t name, std::uint64_t* native)
{
    *native = vise::view(name) == "VISE::_REQUEST_MODEL_OUTFIT" ? vise::items::request_model_outfit_hash :
              vise::view(name) == "VISE::_IS_MISSION_ACTIVE"    ? mission_native :
              vise::view(name) == "VISE::_SHOW_OBJECTIVE"       ? show_native :
              vise::view(name) == "VISE::_CLEAR_OBJECTIVE"      ? clear_native
                                                                : 0;
    return *native ? VISE_OK : VISE_ERR_NOT_FOUND;
}

vise_status_t VISE_CALL can(void*, vise_str_view_t, std::int32_t* answer)
{
    *answer = 1;
    return VISE_OK;
}

void VISE_CALL log_line(void*, vise_log_level_t, vise_str_view_t text)
{
    std::printf("%.*s\n", static_cast<int>(text.len), text.data);
}

vise_status_t VISE_CALL invoke(void*, std::uint64_t native, vise_native_ctx_v1* call)
{
    const auto* args = call->args;
    const auto answer = [&](std::uint64_t value) {
        call->returns[0] = value;
        call->return_count = 1;
        return VISE_OK;
    };
    const auto handle = [&](std::uint64_t value) {
        call->returns[1] = value;
        call->return_count = 2;
        return VISE_OK;
    };
    const auto number = [&](float value) {
        std::uint64_t cell = 0;
        std::memcpy(&cell, &value, sizeof(value));
        return answer(cell);
    };
    const auto spawn = [&](bool person) {
        float heading = 0;
        std::memcpy(&heading, args + 3, sizeof(heading));
        fake.things[++fake.next] = {args[0], vector(args + 1), heading, {}, 0, 0, 0, person};
        fake.requests[++fake.last_request] = fake.next;
        return answer(fake.last_request);
    };
    const auto thing = [&]() -> Body& { return fake.things[args[1]]; };
    switch (native) {
    case PLAYER::PLAYER_PED_ID: return handle(1);
    case STREAMING::IS_MODEL_VALID:
    case STREAMING::HAS_MODEL_LOADED:
    case MISC::_HAS_OUTFIT_REQUEST_LOADED:
    case INVENTORY::_APPLY_INVENTORY_ITEM_TO_PED: return answer(1);
    case vise::spawn::create_ped_tracked_hash: return spawn(true);
    case vise::spawn::create_vehicle_tracked_hash: return spawn(false);
    case vise::spawn::create_result_hash:
        call->returns[0] = 2;
        call->returns[1] = 0;
        call->returns[2] = fake.requests[static_cast<std::uint32_t>(args[0])];
        call->return_count = 3;
        return VISE_OK;
    case vise::spawn::create_release_hash: return answer(1);
    case vise::items::request_model_outfit_hash: ++fake.outfits; return handle(77);
    case MISC::_RELEASE_OUTFIT_REQUEST: --fake.outfits; return VISE_OK;
    case PED::_GET_EQUIPPED_OUTFIT_FOR_PED: return answer(0x1234);
    case ENTITY::DOES_ENTITY_EXIST: return answer(fake.things.contains(args[1]));
    case ENTITY::GET_ENTITY_COORDS: {
        const auto place = thing().place;
        std::memcpy(call->returns, &place, sizeof(place));
        call->return_count = 2;
        return VISE_OK;
    }
    case ENTITY::GET_ENTITY_SPEED: return number(thing().goal ? thing().pace : 0);
    case PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING: {
        const auto place = road_within(25, vector(args));
        if (!place)
            return answer(0);
        const float heading = heading_to({}, *place);
        std::memcpy(reinterpret_cast<void*>(args[2]), &*place, sizeof(*place));
        std::memcpy(reinterpret_cast<void*>(args[3]), &heading, sizeof(heading));
        return answer(1);
    }
    case PATH::GET_NTH_CLOSEST_VEHICLE_NODE_FAVOUR_DIRECTION: {
        const auto place = road_within(50, vector(args));
        if (!place)
            return answer(0);
        const float heading = heading_to(*place, vector(args + 2)) + (fake.lanes_lead_away ? 3.f : 0.f);
        std::memcpy(reinterpret_cast<void*>(args[5]), &*place, sizeof(*place));
        std::memcpy(reinterpret_cast<void*>(args[6]), &heading, sizeof(heading));
        return answer(1);
    }
    case VEHICLE::BRING_VEHICLE_TO_HALT: thing().goal.reset(); return VISE_OK;
    case ENTITY::SET_ENTITY_COORDS_NO_OFFSET:
        if (fake.movable)
            thing().place = vector(args + 2);
        return VISE_OK;
    case PED::SET_PED_INTO_VEHICLE:
        thing().car = args[3];
        thing().seat = static_cast<int>(args[4]);
        return VISE_OK;
    case TASK::TASK_ENTER_VEHICLE:
        thing().car = args[3];
        thing().seat = static_cast<int>(args[5]);
        return VISE_OK;
    case TASK::TASK_LEAVE_ANY_VEHICLE:
        thing().place = fake.things[thing().car].place;
        thing().car = 0;
        return VISE_OK;
    case PED::IS_PED_IN_ANY_VEHICLE: return answer(thing().car != 0);
    case VEHICLE::GET_PED_IN_VEHICLE_SEAT:
        for (const auto& [id, body] : fake.things)
            if (body.car == args[1] && body.seat == static_cast<int>(args[2]))
                return handle(id);
        return handle(0);
    case TASK::TASK_VEHICLE_DRIVE_TO_COORD:
        fake.things[args[3]].goal = fake.strays ? Vec3{4000, 0, 0} : vector(args + 4);
        fake.things[args[3]].pace = fake.jammed ? 0.f : 26.f;
        return VISE_OK;
    case TASK::TASK_HELI_MISSION: {
        auto goal = vector(args + 8);
        if (fake.hovers && args[10] == 18)
            goal.z += 15;
        fake.things[args[3]].goal = goal;
        fake.things[args[3]].pace = 30;
        return VISE_OK;
    }
    case ENTITY::SET_ENTITY_VELOCITY: {
        const auto speed = vector(args + 2);
        auto& place = thing().place;
        place = {place.x + speed.x * 0.05f, place.y + speed.y * 0.05f, std::max(0.f, place.z + speed.z * 0.05f)};
        return VISE_OK;
    }
    case ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND: return number(thing().place.z + 1);
    case SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE: {
        const auto from = vector(args), to = vector(args + 2);
        fake.hit = from.z > 0 && to.z < 0 ? std::optional(Vec3{from.x, from.y, 0}) : std::nullopt;
        return answer(fake.field);
    }
    case SHAPETEST::GET_SHAPE_TEST_RESULT: {
        const std::int32_t hit = fake.hit.has_value();
        std::memcpy(reinterpret_cast<void*>(args[1]), &hit, sizeof(hit));
        if (fake.hit)
            std::memcpy(reinterpret_cast<void*>(args[2]), &*fake.hit, sizeof(Vec3));
        return answer(2);
    }
    case TASK::TASK_VEHICLE_DRIVE_WANDER:
        fake.things[args[3]].goal = Vec3{4000, 0, 0};
        fake.things[args[3]].pace = 14;
        return VISE_OK;
    case TASK::TASK_FOLLOW_NAV_MESH_TO_COORD: {
        Vec3 goal;
        std::memcpy(&goal, reinterpret_cast<const char*>(args[2]) + 8, sizeof(goal));
        thing().goal = goal;
        thing().pace = 4;
        return VISE_OK;
    }
    case VEHICLE::_SET_VEHICLE_SPECIAL_LIGHTS: fake.siren = args[2] != 0; return VISE_OK;
    case VEHICLE::IS_VEHICLE_SIREN_ON: return answer(fake.siren);
    case ENTITY::_DELETE_ENTITY_DEFERRED: return VISE_OK;
    case VEHICLE::DELETE_VEHICLE:
    case ENTITY::DELETE_ENTITY: {
        std::uint64_t target[2];
        std::memcpy(target, reinterpret_cast<const void*>(args[0]), sizeof(target));
        fake.things.erase(target[1]);
        return VISE_OK;
    }
    case vise::pools::snapshot_hash: ++fake.walks; return answer(fake.things.size());
    case vise::pools::snapshot_at_hash: return handle(std::next(fake.things.begin(), static_cast<int>(args[1]))->first);
    case ENTITY::SET_ENTITY_INVINCIBLE: fake.invincible = args[2] != 0; return VISE_OK;
    case ENTITY::SET_ENTITY_HEALTH: fake.health = static_cast<int>(args[2]); return VISE_OK;
    case ENTITY::GET_ENTITY_HEALTH: return answer(static_cast<std::uint64_t>(fake.health));
    case PED::GET_PED_MAX_HEALTH: return answer(200);
    case ENTITY::IS_ENTITY_DEAD: return answer(args[1] == 1 && fake.health <= 0);
    case mission_native: return answer(fake.mission);
    case show_native: fake.objective = reinterpret_cast<const char*>(args[0]); return answer(1);
    case clear_native: fake.objective.clear(); return answer(1);
    case MAP::BLIP_ADD_FOR_COORDS: ++fake.marks; return answer(9);
    case MAP::REMOVE_BLIP: --fake.marks; return VISE_OK;
    case PLAYER::GET_PLAYER_WANTED_LEVEL: return answer(static_cast<std::uint64_t>(fake.stars));
    case PLAYER::CLEAR_PLAYER_WANTED_LEVEL: fake.stars = 0; return VISE_OK;
    case PLAYER::SET_EVERYONE_IGNORE_PLAYER: fake.ignored = args[2] != 0; return VISE_OK;
    case PED::RESURRECT_PED:
        if (fake.missed_revives > 0)
            --fake.missed_revives;
        else
            fake.health = 200;
        return VISE_OK;
    case PED::IS_PED_RAGDOLL: return answer(args[1] == 1 && fake.ragdoll);
    case PED::_REQUEST_RAGDOLL_FOR_PED: fake.ragdoll = true; return answer(1);
    case PED::SET_PED_CAN_RAGDOLL: fake.ragdoll = fake.ragdoll && args[2]; return VISE_OK;
    default: return VISE_OK;
    }
}

void move(float time)
{
    for (auto& [id, body] : fake.things) {
        if (body.car) {
            body.place = fake.things[body.car].place;
            continue;
        }
        if (!body.goal)
            continue;
        const float left = distance(body.place, *body.goal), step = body.pace * time;
        if (left <= step) {
            body.place = *body.goal;
            body.goal.reset();
            continue;
        }
        body.place.x += (body.goal->x - body.place.x) * step / left;
        body.place.y += (body.goal->y - body.place.y) * step / left;
        body.place.z += (body.goal->z - body.place.z) * step / left;
    }
}

}

int main()
{
    vise_host_api_v1 api{};
    api.size = sizeof(api);
    api.abi_major = VISE_ABI_MAJOR;
    api.abi_minor = VISE_ABI_MINOR;
    api.log = log_line;
    api.query_capability = can;
    api.invoke_native = invoke;
    api.resolve_native_name = resolve;
    World world{vise::Host(&api)};
    std::uint64_t now = 1'000;

    Death death;
    Down down;
    const auto wait = [&](std::uint64_t time, auto&& each) {
        for (const auto end = now + time; now < end; now += 50) {
            if (fake.burning && !fake.invincible)
                fake.health = 0;
            death.update(world, now);
            down.update(world, now);
            each();
            world.tick(now);
            move(0.05f);
        }
    };
    const auto nothing = [] {};

    wait(200, nothing);
    die(world, false);
    wait(100, nothing);
    expect(death.dead(), "dying is noticed");
    revive(world, Revival::resurrect);
    down.start(world, Pose::relax, now);
    wait(1'000, nothing);
    expect(death.back() && fake.ragdoll && fake.invincible, "revived and kept down");
    down.get_up(world, 0.5f, now);
    wait(2'000, nothing);
    expect(!fake.ragdoll && !fake.invincible && fake.health == 100, "up again with half health");

    down.start(world, Pose::relax, now);
    down.let_go(world);
    expect(!fake.invincible && !down.on(), "letting go halfway leaves nothing behind");

    Skip skip;
    expect(!skip.update(true, 0) && !skip.update(true, 2'000), "a button that was already down doesn't skip");
    expect(!skip.update(false, 2'100) && !skip.update(true, 2'200) && !skip.update(true, 3'100) && skip.update(true, 3'200), "holding a second skips");

    {
        Ambulance ambulance(world);
        const Ambulance::Order order{paints[0], Look::uniform, 200};
        expect(ambulance.call(world.player(), order, now), "an ambulance is called");
        bool helped = false, silent = false;
        float nearest = 1'000;
        wait(90'000, [&] {
            ambulance.update(now);
            helped |= ambulance.helper().step() == Medic::Step::treating;
            if (ambulance.step() == Ambulance::Step::driving)
                nearest = std::min(nearest, ambulance.left());
            silent |= ambulance.step() == Ambulance::Step::driving && !fake.siren;
        });
        std::printf("%s\n", ambulance.describe().c_str());
        expect(!silent, "the siren is on while it drives to you");
        expect(nearest > 8, "the ambulance stops before it reaches you");
        expect(helped, "the medic treats you");
        expect(!fake.siren, "the siren is off when it leaves");
        expect(ambulance.step() == Ambulance::Step::gone, "the ambulance drives off");
        wait(5'000, nothing);
        expect(fake.things.size() == 1 && world.empty() && fake.outfits == 0, "nobody is left behind");

        for (const bool away : {false, true}) {
            fake.lanes_lead_away = away;
            ambulance.call(world.player(), order, now);
            wait(300, [] {});
            const auto& car = fake.things.rbegin()->second;
            expect(!car.person && std::cos(car.heading - heading_to(car.place, {})) > 0, "the ambulance starts facing you");
        }
        fake.lanes_lead_away = false;
        ambulance.call(world.player(), order, now);
        wait(5'000, [&] { ambulance.update(now); });
        expect(fake.things.size() == 4, "a car and two people");
        ambulance.dismiss();
        wait(5'000, nothing);
        expect(fake.things.size() == 1 && fake.outfits == 0, "stopping halfway leaves nobody behind");

        fake.roads = false;
        expect(!ambulance.call(world.player(), order, now) && ambulance.step() == Ambulance::Step::failed, "no road, no ambulance");
        fake.roads = true;
    }

    Rescue rescue(world, death);
    bool held = false;
    const auto play = [&](std::uint64_t time) {
        std::uint64_t dead_since = 0;
        wait(time, [&] {
            rescue.update(held, now);
            dead_since = fake.health > 0 ? 0 : dead_since ? dead_since : now;
            if (dead_since && now - dead_since > 7'500)
                fake.health = 200;
        });
    };
    const auto clean = [&] { return fake.things.size() == 1 && world.empty() && !fake.outfits && !fake.ignored && !fake.invincible && !fake.marks &&
                                  fake.objective.empty(); };

    play(500);
    fake.walks = 0;
    fake.stars = 3;
    die(world, false);
    play(3'000);
    expect(rescue.phase() == Rescue::Step::down && fake.ragdoll && fake.invincible && fake.ignored && !fake.stars, "dying keeps you down and safe");
    expect(fake.objective.starts_with("An ambulance") && fake.marks == 1, "you see that help is coming");
    play(100'000);
    expect(rescue.phase() == Rescue::Step::ready && fake.health == 100 && !fake.ragdoll && clean(), "the medics get you up");
    expect(fake.walks <= (REALDEATH_DEV ? 3 : 0), "cleaning up doesn't slow the game down");

    die(world, false);
    play(3'000);
    held = true;
    play(1'500);
    held = false;
    expect(fake.health == 0, "skipping lets you die");
    play(15'000);
    expect(rescue.phase() == Rescue::Step::ready && fake.health == 200 && clean(), "after skipping the game respawns you");

    fake.burning = true;
    die(world, false);
    play(3'000);
    expect(rescue.phase() == Rescue::Step::down, "you stay alive when something keeps hurting you");
    fake.burning = false;
    play(100'000);
    expect(rescue.phase() == Rescue::Step::ready && clean(), "and get up after that");

    fake.missed_revives = 3;
    die(world, false);
    play(4'000);
    expect(rescue.phase() == Rescue::Step::down, "reviving is tried again");
    play(100'000);
    fake.missed_revives = 1'000;
    die(world, false);
    play(15'000);
    expect(!fake.invincible && fake.health == 200 && clean(), "giving up on reviving leaves nothing behind");
    fake.missed_revives = 0;

    fake.jammed = true;
    die(world, false);
    play(70'000);
    expect(rescue.phase() == Rescue::Step::ready && fake.health == 100 && clean(), "an ambulance in a jam still gets to you");

    fake.movable = false;
    die(world, false);
    play(89'000);
    expect(rescue.phase() == Rescue::Step::down, "you wait for a slow ambulance");
    play(5'000);
    expect(fake.health == 0, "after 90 seconds you get the normal respawn");
    play(15'000);
    expect(clean(), "a stuck ambulance leaves nothing behind");

    fake.field = true;
    for (const bool strays : {false, true}) {
        fake.strays = strays;
        fake.jammed = !strays;
        die(world, false);
        int seen_after = 0;
        for (int i = 1; i <= 160; ++i) {
            play(1'000);
            if (!seen_after && fake.objective.starts_with("A helicopter"))
                seen_after = i;
        }
        expect(strays ? seen_after > 0 && seen_after < 30 : seen_after >= 40 && seen_after < 45, "a helicopter takes over from an ambulance that takes long");
        expect(rescue.phase() == Rescue::Step::ready && fake.health == 100 && clean(), "and gets you up, with both of them gone");
    }
    fake.strays = false;
    fake.field = false;
    fake.jammed = false;
    fake.movable = true;

    fake.only_road = Vec3{90, 120, 25};
    die(world, false);
    play(110'000);
    expect(rescue.phase() == Rescue::Step::ready && fake.health == 100 && clean(), "an ambulance also comes when the road is far away");

    fake.only_road = Vec3{500, 0, 0};
    fake.field = true;
    for (const bool hovers : {false, true}) {
        fake.hovers = hovers;
        die(world, false);
        play(3'000);
        const auto inside = std::ranges::count_if(fake.things, [](const auto& thing) { return thing.second.car != 0; });
        expect(fake.objective.starts_with("A helicopter") && fake.things.size() == 5 && inside == 3, "far from a road a helicopter with a crew comes");
        play(120'000);
        expect(rescue.phase() == Rescue::Step::ready && fake.health == 100 && clean(), "the helicopter lands and its medics get you up");
    }
    fake.field = false;
    fake.only_road.reset();

    fake.mission = true;
    die(world, false);
    play(3'000);
    expect(fake.health == 0 && clean(), "missions handle dying themselves");
    play(10'000);
    fake.mission = false;
    std::puts("ok");
}
