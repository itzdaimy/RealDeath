#include "rescue/down.hpp"
#include "rescue/death.hpp"

#include <string>

namespace realdeath {

using namespace vise::natives;

void revive(const World& world, Revival way)
{
    const auto& game = world.game;
    const auto me = world.player();
    world.log("reviving, " + std::string(revival_names[static_cast<std::size_t>(way)]));
    switch (way) {
    case Revival::resurrect: game.run(PED::RESURRECT_PED, me); break;
    case Revival::revive_injured: game.run(PED::REVIVE_INJURED_PED, me); break;
    case Revival::revive_dying: game.run(PED::_REVIVE_DYING_PED, me); break;
    case Revival::network:
        game.run(NETWORK::NETWORK_RESURRECT_LOCAL_PLAYER, world.position(me), world.heading(me), 0, false, NativeHandle{}, false);
        break;
    }
}

bool Down::start(const World& world, Pose wanted, std::uint64_t now)
{
    let_go(world);
    person = world.player();
    if (!person.valid())
        return false;
    pose = wanted;
    since = next = now;
    world.game.run(ENTITY::SET_ENTITY_INVINCIBLE, person, true);
    world.game.run(PED::SET_PED_CAN_RAGDOLL, person, true);
    world.log("staying down, " + std::string(pose_names[static_cast<std::size_t>(pose)]));
    update(world, now);
    return true;
}

void Down::update(const World& world, std::uint64_t now)
{
    if (!person.valid())
        return;
    if (world.player() != person)
        return let_go(world);
    if (rising) {
        if (now >= rising)
            let_go(world);
        return;
    }
    if (now < next)
        return;
    next = now + 250;
    lie_down(world);
}

void Down::lie_down(const World& world) const
{
    const auto& game = world.game;
    if (pose == Pose::knocked_out) {
        if (!game.read<bool>(PED::WAS_PED_KNOCKED_OUT, person).value_or(false))
            game.run(PED::_SET_KNOCKED_OUT_STATE, person, true, false);
        return;
    }
    const vise::game::Ragdoll ragdoll(world.host);
    if (ragdoll.is_ragdoll(person))
        return;
    constexpr int least = 20'000, most = 30'000;
    vise::game::RagdollParams wanted;
    wanted.type_hash = pose == Pose::relax ? vise::game::Ragdoll::kTypeRelax : vise::game::Ragdoll::kTypeScript;
    wanted.min_time_ms = least;
    wanted.max_time_ms = most;
    (void)ragdoll.request(person, wanted);
}

void Down::get_up(const World& world, float health_part, std::uint64_t now)
{
    constexpr std::uint64_t rising_time = 1'500;
    if (!on())
        return;
    if (pose == Pose::knocked_out)
        world.game.run(PED::_REMOVE_KNOCKED_OUT_STATE, person);
    else
        world.game.run(PED::SET_PED_CAN_RAGDOLL, person, false);
    set_health(world, person, health_part);
    rising = now + rising_time;
    world.log("getting up");
}

void Down::let_go(const World& world, bool stand)
{
    if (person.valid() && world.player() == person) {
        if (!rising && pose == Pose::knocked_out)
            world.game.run(PED::_REMOVE_KNOCKED_OUT_STATE, person);
        if (stand && !rising && pose != Pose::knocked_out)
            world.game.run(PED::SET_PED_CAN_RAGDOLL, person, false);
        world.game.run(PED::SET_PED_CAN_RAGDOLL, person, true);
        world.game.run(ENTITY::SET_ENTITY_INVINCIBLE, person, false);
    }
    person = {};
    rising = 0;
}

}
