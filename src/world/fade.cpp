#include "world/fade.hpp"

#include <utility>

namespace realdeath {

using namespace vise::natives;

namespace {

constexpr std::uint32_t our_fade = 0x5D3A7710;

std::string thread_name(const World& world)
{
    return "thread " + std::to_string(world.game.read<std::int32_t>(SCRIPT::GET_ID_OF_THIS_THREAD).value_or(0));
}

}

void Fade::out(int time)
{
    if (std::exchange(wanted, true))
        return;
    world.log("fade: to black, " + thread_name(world));
    world.game.run(CAMERA::_INITIATE_SCREEN_FADE_OUT, our_fade, time, 0, 0, 0, false, 0, 0);
}

void Fade::in(int time)
{
    if (!std::exchange(wanted, false))
        return;
    world.log("fade: picture back, " + thread_name(world));
    world.game.run(CAMERA::_REVOKE_SCREEN_FADE_OUT, our_fade, time, 0);
}

bool Fade::black() const
{
    return world.game.read<bool>(CAMERA::IS_SCREEN_FADED_OUT).value_or(false);
}

}
