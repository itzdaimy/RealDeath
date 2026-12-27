#include "world/eyes.hpp"
#include "game/text.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr int head_bone = 31086, usual_order = 2;
constexpr std::uint32_t scripted_camera = 0x019286A9;
constexpr float wide = 65, closest = 0.12f;
constexpr float in_front = 0.12f, above = 0.06f;
constexpr float steepest = 1.48f;
constexpr int long_enough = 5;

bool in_first_person(const World& world)
{
    return world.game.read<bool>(CAMERA::_IS_IN_FULL_FIRST_PERSON_MODE).value_or(false);
}

Vec3 where_you_look(const World& world)
{
    const auto turn = world.game.read<Vec3>(CAMERA::GET_GAMEPLAY_CAM_ROT, usual_order).value_or(Vec3{});
    return {std::clamp(turn.x, -steepest, steepest), 0, turn.z};
}

}

void Eyes::open(NativeHandle who, View wanted)
{
    close();
    person = who;
    view = wanted;
    had_it = in_first_person(world);
    held = lost = 0;
    if (view == View::by_mod)
        use_own();
    update();
}

bool Eyes::ready() const
{
    return view != View::by_game || held >= long_enough;
}

Vec3 Eyes::head() const
{
    const auto place = world.position(person);
    const auto bone = world.game.read<Vec3>(PED::GET_PED_BONE_COORDS, person, head_bone, Vec3{}).value_or(Vec3{});
    if (const float away = distance(bone, place); away < 0.2f || away > 2)
        return {0, in_front, 0.62f};
    const float facing = world.heading(person), sine = std::sin(facing), cosine = std::cos(facing);
    const float x = bone.x - place.x, y = bone.y - place.y;
    return {cosine * x + sine * y, cosine * y - sine * x + in_front, bone.z - place.z + above};
}

void Eyes::use_own()
{
    const auto& game = world.game;
    close();
    view = View::by_mod;
    camera = game.read<std::int32_t>(CAMERA::CREATE_CAMERA_WITH_PARAMS, scripted_camera, world.position(person), where_you_look(world), wide, true,
                                     usual_order).value_or(-1);
    if (camera < 0 || !game.read<bool>(CAMERA::DOES_CAM_EXIST, camera).value_or(false)) {
        world.log("eyes: no camera");
        camera = -1;
        view = View::behind;
        return;
    }
    const auto place = head();
    world.log("eyes: own camera at " + fixed(place.x, 2) + " " + fixed(place.y, 2) + " " + fixed(place.z, 2));
    game.run(CAMERA::ATTACH_CAM_TO_ENTITY, camera, person, place, true);
    game.run(CAMERA::SET_CAM_NEAR_CLIP, camera, closest);
    game.run(CAMERA::RENDER_SCRIPT_CAMS, true, false, 0, true, false, 0);
}

void Eyes::update()
{
    if (view == View::by_game) {
        if (in_first_person(world)) {
            ++held;
            return;
        }
        lost += ready();
        held = 0;
        world.game.run(CAMERA::_SET_VIEW_MODE_FIRST_PERSON, true);
    } else if (camera >= 0)
        world.game.run(CAMERA::SET_CAM_ROT, camera, where_you_look(world), usual_order, false);
}

void Eyes::close()
{
    if (std::exchange(view, View::behind) == View::by_game) {
        world.log(std::string("eyes: first person ") + yes_no(held > 0) + ", lost " + std::to_string(lost) + " times");
        if (!had_it)
            world.game.run(CAMERA::_SET_VIEW_MODE_FIRST_PERSON, false);
    }
    if (const auto old = std::exchange(camera, -1); old >= 0) {
        world.game.run(CAMERA::SET_CAM_ACTIVE, old, false);
        world.game.run(CAMERA::RENDER_SCRIPT_CAMS, false, false, 0, true, false, 0);
        world.game.run(CAMERA::DESTROY_CAM, old, false);
    }
}

}
