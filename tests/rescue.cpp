#include "game/files.hpp"
#include "game/heat.hpp"
#include "game/settings.hpp"
#include "rescue/admission.hpp"
#include "rescue/hospitals.hpp"
#include "rescue/rescue.hpp"
#include "rescue/ride.hpp"
#include "rescue/stretcher.hpp"

#include <process.h>

#include <vise_builtins.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <tuple>
#include <utility>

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
    std::uint64_t holder = 0;
    float lean = 0;
    bool posed = false;
    Vec3 offset;
};

constexpr std::uint64_t gunman = 50;
constexpr std::uint64_t gurney = vise::game::model_hash64("prop_am_gurney_01a");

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
    int seats = 4;
    bool black = false;
    bool frozen = false;
    bool room_ready = true;
    int pinned = 0;
    bool has_view = true;
    bool first_person = false;
    int cameras = 0;
    float pitch = 1;
    bool enemy = false;
    bool gurneys = true;
    bool attachable = true;
    bool zigzags = false;
    float clock = 0;
    bool lucia = false;
    bool collides = true;
    bool doors = false;
    std::string objective;
} fake;

std::optional<Vec3> road_within(float reach, Vec3 from)
{
    const auto road = fake.only_road.value_or(from);
    return fake.roads && flat_distance(road, from) <= reach ? std::optional(road) : std::nullopt;
}

std::filesystem::path own_file()
{
    return std::filesystem::temp_directory_path() / ("RealDeath-check-" + std::to_string(_getpid()) + ".ini");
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
    case STREAMING::IS_MODEL_VALID: return answer(args[0] != gurney || fake.gurneys);
    case STREAMING::HAS_MODEL_LOADED:
    case MISC::_HAS_OUTFIT_REQUEST_LOADED:
    case INVENTORY::_APPLY_INVENTORY_ITEM_TO_PED: return answer(1);
    case vise::spawn::create_ped_tracked_hash: return spawn(true);
    case vise::spawn::create_vehicle_tracked_hash: return spawn(false);
    case vise::spawn::create_object_tracked_hash:
        fake.things[++fake.next] = {args[0], vector(args + 1), 0, {}, 0, 0, 0, false};
        fake.requests[++fake.last_request] = fake.next;
        return answer(fake.last_request);
    case ENTITY::GET_ENTITY_MODEL: return answer(thing().model);
    case MISC::GET_MODEL_DIMENSIONS: {
        const Vec3 half = args[0] == gurney ? Vec3{0.35f, 1, 0.5f} : Vec3{1.1f, 3, 1};
        const Vec3 low{-half.x, -half.y, -half.z};
        std::memcpy(reinterpret_cast<void*>(args[1]), &low, sizeof(low));
        std::memcpy(reinterpret_cast<void*>(args[2]), &half, sizeof(half));
        return VISE_OK;
    }
    case ENTITY::ATTACH_ENTITY_TO_ENTITY:
        thing().holder = args[3];
        thing().offset = vector(args + 5);
        thing().lean = vector(args + 7).x;
        return VISE_OK;
    case ENTITY::SET_ENTITY_ROTATION:
        thing().lean = vector(args + 2).x;
        thing().heading = vector(args + 2).z;
        return VISE_OK;
    case TASK::TASK_START_SCENARIO_IN_PLACE_HASH: thing().posed = true; return VISE_OK;
    case ENTITY::DETACH_ENTITY: thing().holder = 0; return VISE_OK;
    case ENTITY::IS_ENTITY_ATTACHED: return answer(thing().holder != 0);
    case ENTITY::GET_ENTITY_HEADING: return number(thing().heading);
    case ENTITY::SET_ENTITY_HEADING: std::memcpy(&thing().heading, args + 2, sizeof(float)); return VISE_OK;
    case ENTITY::SET_ENTITY_COLLISION:
        if (args[1] == 1)
            fake.collides = args[2] != 0;
        return VISE_OK;
    case VEHICLE::SET_VEHICLE_DOOR_OPEN: fake.doors = true; return VISE_OK;
    case VEHICLE::SET_VEHICLE_DOOR_SHUT: fake.doors = false; return VISE_OK;
    case PLAYER::_GET_PLAYER_CHARACTER_HASH: return answer(fake.lucia ? 0xD058819F : 0x072B3FF4);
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
        thing().posed = false;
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
    case PED::GET_VEHICLE_PED_IS_USING: return handle(thing().car);
    case TASK::CLEAR_PED_TASKS_IMMEDIATELY:
        thing().car = 0;
        thing().goal.reset();
        thing().posed = false;
        return VISE_OK;
    case ENTITY::GET_ENTITY_ROTATION: {
        const Vec3 turn{thing().lean, 0, thing().heading};
        std::memcpy(call->returns, &turn, sizeof(turn));
        call->return_count = 2;
        return VISE_OK;
    }
    case VEHICLE::GET_VEHICLE_MODEL_NUMBER_OF_SEATS: return answer(static_cast<std::uint64_t>(fake.seats));
    case ENTITY::FREEZE_ENTITY_POSITION:
        if (args[1] == 1)
            fake.frozen = args[2] != 0;
        return VISE_OK;
    case CAMERA::_INITIATE_SCREEN_FADE_OUT: fake.black = true; return VISE_OK;
    case CAMERA::_REVOKE_SCREEN_FADE_OUT: fake.black = false; return VISE_OK;
    case CAMERA::IS_SCREEN_FADED_OUT: return answer(fake.black);
    case CAMERA::_SET_VIEW_MODE_FIRST_PERSON: fake.first_person = args[0] != 0; return VISE_OK;
    case CAMERA::_CAM_SET_GAMEPLAY_HEADING_AND_PITCH: std::memcpy(&fake.pitch, args + 1, sizeof(fake.pitch)); return VISE_OK;
    case CAMERA::_IS_IN_FULL_FIRST_PERSON_MODE: return answer(fake.first_person);
    case CAMERA::CREATE_CAMERA_WITH_PARAMS: ++fake.cameras; return answer(3);
    case CAMERA::DOES_CAM_EXIST: return answer(fake.cameras > 0);
    case CAMERA::DESTROY_CAM: --fake.cameras; return VISE_OK;
    case ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION:
    case INTERIOR::IS_VALID_INTERIOR: return answer(1);
    case INTERIOR::GET_INTERIOR_AT_COORDS: return answer(7);
    case INTERIOR::IS_INTERIOR_READY: return answer(fake.room_ready);
    case INTERIOR::PIN_INTERIOR_IN_MEMORY: ++fake.pinned; return VISE_OK;
    case INTERIOR::UNPIN_INTERIOR: --fake.pinned; return VISE_OK;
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
    case OBJECT::DELETE_OBJECT:
    case ENTITY::DELETE_ENTITY: {
        std::uint64_t target[2];
        std::memcpy(target, reinterpret_cast<const void*>(args[0]), sizeof(target));
        fake.things.erase(target[1]);
        return VISE_OK;
    }
    case vise::pools::snapshot_hash:
        expect(args[0] != static_cast<std::uint64_t>(vise::pools::Kind::object), "nobody lists every object, the game crashes on it");
        ++fake.walks;
        return answer(fake.things.size());
    case vise::pools::snapshot_at_hash: return handle(std::next(fake.things.begin(), static_cast<int>(args[1]))->first);
    case ENTITY::SET_ENTITY_INVINCIBLE: fake.invincible = args[2] != 0; return VISE_OK;
    case ENTITY::SET_ENTITY_HEALTH: fake.health = static_cast<int>(args[2]); return VISE_OK;
    case ENTITY::GET_ENTITY_HEALTH: return answer(static_cast<std::uint64_t>(fake.health));
    case PED::GET_PED_MAX_HEALTH: return answer(200);
    case ENTITY::IS_ENTITY_DEAD: return answer(args[1] == 1 && fake.health <= 0);
    case ITEMSETS::CREATE_ITEMSET: return answer(1);
    case ITEMSETS::GET_ITEMSET_SIZE: return answer(fake.things.contains(gunman));
    case ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET: return answer(gunman);
    case MISC::_GET_PED_FROM_INDEXED_ITEM: return handle(gunman);
    case PED::IS_PED_IN_COMBAT: return answer(args[1] == gunman && fake.enemy);
    case TASK::CLEAR_PED_TASKS: fake.enemy = fake.enemy && args[1] != gunman; return VISE_OK;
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
    fake.clock += time;
    for (auto& [id, body] : fake.things) {
        if (body.car) {
            body.place = fake.things[body.car].place;
            continue;
        }
        if (body.holder && !body.posed && (id != 1 || fake.attachable)) {
            const auto& holder = fake.things[body.holder];
            body.heading = holder.heading;
            body.place = beside(holder.place, holder.heading, body.offset.x, body.offset.y, body.offset.z);
            continue;
        }
        if (!body.goal)
            continue;
        const float left = distance(body.place, *body.goal), step = body.pace * time;
        if (left > step && body.person)
            body.heading = heading_to(body.place, *body.goal);
        if (left <= step) {
            body.place = *body.goal;
            body.goal.reset();
            continue;
        }
        const float up = body.place.z + (body.goal->z - body.place.z) * step / left;
        if (body.person && fake.zigzags) {
            body.heading += 0.4f * std::sin(fake.clock * 3);
            body.place = beside(body.place, body.heading, 0, step);
        } else {
            body.place.x += (body.goal->x - body.place.x) * step / left;
            body.place.y += (body.goal->y - body.place.y) * step / left;
        }
        body.place.z = up;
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
            fake.first_person &= fake.has_view;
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

    {
        alignas(16) std::uint32_t record[56]{};
        record[0] = 2;
        record[1] = 1;
        record[48] = 4;
        record[49] = 1;
        record[52] = 0xB846A9F9;
        record[53] = 0x6B1418B5;
        const auto place = reinterpret_cast<std::uintptr_t>(record);
        HeatRecords records;
        records.inspect(place, place + sizeof(record));
        expect(records.clear() == 1 && !record[52] && record[53] == 0x6B1418B5, "the heat the police keep is cleared");
    }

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

    {
        const auto file = own_file();
        std::filesystem::remove(file);
        const Settings settings(file);
        expect(settings.hospital() && read_file(file).find("hospital=1") != std::string::npos, "the settings file is made with everything on");
        write_file(file, "[RealDeath]\r\nhospital=0\r\n");
        expect(!settings.hospital() && !Settings(file).hospital(), "an option can be turned off, and stays off");
        expect(std::ranges::all_of(hospitals, [&](const Hospital& one) { return read_file(file).find(std::string(one.name) + "=1") != std::string::npos; }),
               "every hospital gets a line in an older settings file");
        std::string only_one = "[Hospitals]\r\n";
        for (const auto& one : hospitals)
            only_one += std::string(one.name) + (one.bed ? "=1\r\n" : "=0\r\n");
        write_file(file, only_one);
        const Settings chosen(file);
        const auto* far_away = nearest_hospital({-5600, 5000, 38}, chosen);
        expect(far_away && far_away->name == "Vice City Hospital", "with one hospital on you always go there");
        std::filesystem::remove(file);
    }

    for (const bool flying : {false, true}) {
        for (const auto& [seats, room] : {std::pair{4, true}, {4, false}, {2, true}}) {
            fake.seats = flying && seats == 2 ? 3 : seats;
            fake.room_ready = room;
            fake.has_view = room;
            fake.stars = 2;
            fake.enemy = true;
            fake.things[gunman] = {};
            fake.pitch = 1;
            fake.field = flying;
            const Vec3 home = fake.things[1].place, bed{800, 300, 12}, door{790, 300, 4};
            Fade fade(world);
            Ambulance ambulance(world);
            Helicopter helicopter(world);
            Help& help = flying ? static_cast<Help&>(helicopter) : ambulance;
            Ride ride(world, fade);
            Admission admission(world, fade);
            down.start(world, Pose::relax, now);
            expect(flying ? helicopter.call(world.player(), {}, now) : ambulance.call(world.player(), {paints[0], Look::uniform}, now), "help is called");
            bool rode = false, put = false, vulnerable = false;
            bool own_eyes = true;
            int black = 0, blackest = 0, quiet = 0;
            wait(140'000, [&] {
                own_eyes &= ride.step() != Ride::Step::inside || fake.first_person != (fake.cameras == 1);
                help.update(now);
                ride.update(false, now);
                admission.update(now);
                if (help.treated() && ride.step() == Ride::Step::away && !put)
                    ride.start(help, down, {flying ? 2 : 1}, now);
                rode |= ride.step() == Ride::Step::inside && fake.things[1].car && !fake.black;
                quiet += put && !fake.black && fake.ignored;
                vulnerable |= (ride.step() > Ride::Step::darkening || admission.busy()) && !fake.invincible;
                black = fake.black ? black + 1 : 0;
                blackest = std::max(blackest, black);
                if (ride.over()) {
                    ride.finish();
                    admission.start({Spot{bed, 0, true}, Spot{door}}, now);
                    put = true;
                }
            });
            const bool there = distance(fake.things[1].place, room ? bed : door) < 1;
            expect(rode == (seats == 4), "you ride along when there is a back seat");
            expect(own_eyes && !fake.first_person && !fake.cameras, "you see the ride through your own eyes, and only the ride");
            expect(quiet > 20 * 19 && quiet < 20 * 21 && !fake.ignored && !fake.stars && !fake.enemy, "everyone leaves you alone for 20 seconds after you wake up");
            expect(put && there && admission.in_bed() == room, "you wake up in the room, or at the door when it doesn't load");
            expect(!vulnerable && blackest < 20 * 14, "nothing hurts you on the way, and the screen isn't black for long");
            expect(fake.pitch < 0, "the camera looks down when you wake up");
            expect(!fake.black && !fake.frozen && !fake.invincible && !fake.ragdoll && !fake.pinned && fake.health == 100, "then you're up as normal");
            fake.things.erase(gunman);
            expect(fake.things.size() == 1 && world.empty() && !fake.marks, "and they're gone");
            fake.things[1].place = home;
        }
    }
    fake.seats = 4;
    fake.room_ready = true;
    fake.field = false;
    fake.health = 200;

    for (const bool flying : {false, true}) {
        for (const auto& [gurneys, skips] : {std::pair{true, false}, {true, true}, {false, false}}) {
            fake.gurneys = gurneys;
            fake.attachable = !flying;
            fake.zigzags = true;
            fake.field = flying;
            const Vec3 home = fake.things[1].place;
            Fade fade(world);
            Ambulance ambulance(world);
            Helicopter helicopter(world);
            Help& help = flying ? static_cast<Help&>(helicopter) : ambulance;
            Stretcher stretcher(world, fade);
            Ride ride(world, fade);
            down.start(world, Pose::relax, now);
            expect(flying ? helicopter.call(world.player(), {}, now) : ambulance.call(world.player(), {paints[0], Look::uniform}, now), "help is called");
            bool lay = false, vulnerable = false, pushed = false, rode = false, open = false, asked = false;
            int black = 0, blackest = 0, off = 0, longest_off = 0;
            float moved = 0, medic_turned = 0, gurney_turned = 0;
            std::map<std::uint64_t, float> facing;
            const auto turned = [&](std::uint64_t id) {
                const float before = facing.contains(id) ? facing[id] : fake.things[id].heading;
                facing[id] = fake.things[id].heading;
                return std::abs(std::remainder(facing[id] - before, 6.2832f));
            };
            wait(140'000, [&] {
                help.update(now);
                stretcher.update(skips && stretcher.step() == Stretcher::Step::pushing && now % 3'000 > 500, now);
                ride.update(false, now);
                if (help.here() && !std::exchange(asked, asked || help.here()))
                    stretcher.start(help.crew(), world.player(), {}, now);
                if (help.treated() && stretcher.ready())
                    stretcher.carry(down, now);
                const auto& me = fake.things[1];
                if (stretcher.step() == Stretcher::Step::pushing) {
                    const auto bed = std::ranges::find_if(fake.things, [](const auto& one) { return one.second.model == gurney; });
                    const auto pusher = std::ranges::find_if(fake.things, [&](const auto& one) {
                        return one.first != 1 && one.second.person && bed != fake.things.end() && flat_distance(one.second.place, bed->second.place) < 1.7f;
                    });
                    lay = pusher != fake.things.end() && flat_distance(me.place, bed->second.place) < 0.3f && me.lean > 1.5f;
                    if (lay) {
                        medic_turned += turned(pusher->first);
                        gurney_turned += turned(bed->first);
                    }
                    off = lay ? 0 : off + 1;
                    longest_off = std::max(longest_off, off);
                    pushed |= !fake.black;
                    moved = std::max(moved, flat_distance(me.place, home));
                    open |= fake.doors;
                }
                vulnerable |= (stretcher.carrying() || stretcher.over()) && stretcher.step() != Stretcher::Step::darkening && !fake.invincible;
                black = fake.black ? black + 1 : 0;
                blackest = std::max(blackest, black);
                if (help.treated() && !rode && (stretcher.over() || stretcher.step() == Stretcher::Step::failed)) {
                    rode = true;
                    expect(!me.holder && !me.lean && !fake.frozen && fake.collides && stretcher.skipped() == skips, "you're off the gurney before the ride");
                    stretcher.finish();
                    ride.start(help, down, {.length = 3'000}, now);
                }
                if (ride.over()) {
                    ride.finish();
                    fade.in(0);
                    fake.invincible = false;
                    world.game.run(TASK::CLEAR_PED_TASKS_IMMEDIATELY, world.player(), false, false);
                }
            });
            expect(rode, "you always get into the back");
            std::printf("turned: medic %.2f, gurney %.2f\n", medic_turned, gurney_turned);
            expect(!gurneys || skips || gurney_turned < medic_turned / 2, "the gurney doesn't zigzag along with the medic");
            expect(lay == gurneys && pushed == gurneys && open == gurneys, "you're pushed on a gurney with the doors open, when there is one");
            expect(longest_off < (fake.attachable ? 2 : 25) && (skips || !gurneys || moved > 3), "the gurney takes you along");
            expect(!vulnerable && blackest < 20 * 5, "nothing hurts you on the gurney, and it's only black for a moment");
            expect(stretcher.step() == Stretcher::Step::away, "the gurney is done");
            help.dismiss();
            wait(5'000, nothing);
            expect(!fake.black && !fake.doors && fake.collides && !fake.ragdoll, "the gurney leaves you as you were");
            expect(fake.things.size() == 1 && world.empty() && !fake.outfits, "and is gone");
            fake.things[1] = {};
            fake.things[1].place = home;
        }
    }
    fake.gurneys = fake.attachable = true;
    fake.zigzags = fake.field = false;

    for (const bool lucia : {false, true}) {
        fake.lucia = lucia;
        const Vec3 home = fake.things[1].place;
        Fade fade(world);
        Admission admission(world, fade);
        admission.start({Spot{{800, 300, 12}, 1, true}, Spot{{790, 300, 4}}}, now);
        float facing = 0;
        wait(30'000, [&] {
            admission.update(now);
            if (admission.step() == Admission::Step::lying)
                facing = fake.things[1].heading;
        });
        expect(std::cos(facing - 1) * (lucia ? -1 : 1) > 0.99f, "only Lucia is turned around in bed");
        fake.things[1].place = home;
    }
    fake.lucia = false;
    fake.health = 200;

    const auto options = own_file();
    const auto hospital = [&](bool on) { write_file(options, on ? "[RealDeath]\r\nhospital=1\r\n" : "[RealDeath]\r\nhospital=0\r\n"); };
    hospital(false);
    const Settings settings(options);
    Rescue rescue(world, death, settings);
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

    const auto nearest = [&](Vec3 from) { return nearest_hospital(from, settings)->name; };
    expect(nearest({900, 1900, 3}) == "St. Vitus Medical Center" && nearest({-1500, 3200, 9}) == "Belville Hospital" &&
               nearest({-500, 1000, 3}) == "Vice City Hospital",
           "you go to the nearest hospital");
    expect(nearest({-5600, 5000, 38}) == "Ambrosia Hospital" && nearest({-6400, 500, 9}) == "Capri Regional Medical Center",
           "also in the west");
    expect(std::ranges::all_of(hospitals, [](const Hospital& one) { return one.bed || one.door; }), "every hospital has a place to wake up");

    hospital(true);
    for (const auto& [far, stretcher, skips] : {std::tuple{false, true, false}, {false, true, true}, {false, false, false}, {true, true, false}, {true, true, true}}) {
        const Vec3 home = fake.things[1].place;
        write_file(options, stretcher ? "[RealDeath]\r\nhospital=1\r\n" : "[RealDeath]\r\nhospital=1\r\nstretcher=0\r\n");
        fake.field = far;
        if (far)
            fake.only_road = Vec3{5'000, 0, 0};
        die(world, false);
        bool carried = false, told = false, rode = false;
        for (int i = 0; i < 4'000 && (i < 20 || rescue.phase() != Rescue::Step::ready); ++i) {
            play(50);
            const bool now_carried = rescue.phase() == Rescue::Step::carried;
            carried |= now_carried;
            told |= now_carried && fake.objective.starts_with(far ? "The medics take you to the helicopter." : "The medics take you to the ambulance.");
            rode |= rescue.phase() == Rescue::Step::riding;
            held = skips && now_carried && !fake.black;
        }
        held = false;
        expect(carried == stretcher && told == stretcher, "the medics put you on the stretcher, unless it's off");
        expect(rode != skips && flat_distance(fake.things[1].place, {-1075.74f, 958.43f}) < 1, "then you ride along, or go straight to the hospital when you skip");
        play(60'000);
        expect(rescue.phase() == Rescue::Step::ready && !fake.black && !fake.frozen && fake.collides && !fake.doors && clean(), "and the stretcher leaves nothing behind");
        fake.things[1].place = home;
        fake.only_road.reset();
    }
    fake.field = false;
    hospital(true);

    die(world, false);
    const auto gurney_there = [] { return std::ranges::any_of(fake.things, [](const auto& one) { return one.second.model == gurney; }); };
    for (int i = 0; i < 1'200 && !gurney_there(); ++i)
        play(50);
    expect(gurney_there() && rescue.phase() == Rescue::Step::down, "the stretcher comes while they treat you");
    held = true;
    play(1'500);
    held = false;
    play(20'000);
    expect(!gurney_there() && rescue.phase() == Rescue::Step::ready && fake.health == 200 && !fake.doors && clean(), "skipping before you're on it is a normal respawn");

    for (const bool skips : {false, true}) {
        const Vec3 home = fake.things[1].place;
        die(world, false);
        for (int i = 0; i < 2'000 && rescue.phase() != Rescue::Step::riding; ++i)
            play(50);
        play(4'000);
        expect(rescue.phase() == Rescue::Step::riding && fake.things[1].car && fake.objective.starts_with("You're on your way"), "with the option on you ride along");
        held = skips;
        play(1'500);
        held = false;
        expect(rescue.phase() == (skips ? Rescue::Step::waking : Rescue::Step::riding), "only skipping cuts the ride short");
        play(60'000);
        expect(flat_distance(fake.things[1].place, {-1075.74f, 958.43f}) < 1 && fake.health == 100, "you wake up in the hospital");
        expect(rescue.phase() == Rescue::Step::ready && !fake.black && !fake.frozen && !fake.first_person && clean(), "and nothing is left behind");
        fake.things[1].place = home;
    }

    std::string none = "[RealDeath]\r\nhospital=1\r\n[Hospitals]\r\n";
    for (const auto& one : hospitals)
        none += std::string(one.name) + "=0\r\n";
    write_file(options, none);
    const Vec3 fell = fake.things[1].place;
    die(world, false);
    play(100'000);
    expect(rescue.phase() == Rescue::Step::ready && flat_distance(fake.things[1].place, fell) < 5 && fake.health == 100 && clean(),
           "with every hospital off you get up where you died");
    hospital(false);

    fake.mission = true;
    die(world, false);
    play(3'000);
    expect(fake.health == 0 && clean(), "missions handle dying themselves");
    play(10'000);
    fake.mission = false;
    std::filesystem::remove(options);
    std::puts("ok");
}
