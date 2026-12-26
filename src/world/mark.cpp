#include "world/mark.hpp"

namespace realdeath {

using namespace vise::natives;

void Mark::show(const World& world, Vec3 place)
{
    constexpr std::uint32_t objective_style = 0x1857A152;
    if (blip && distance(at, place) < 0.5f)
        return;
    if (blip)
        world.game.run(MAP::SET_BLIP_COORDS, blip, place);
    else
        blip = world.game.read<std::int32_t>(MAP::BLIP_ADD_FOR_COORDS, objective_style, place).value_or(0);
    at = place;
}

void Mark::hide(const World& world)
{
    if (blip)
        world.game.run(MAP::REMOVE_BLIP, &blip);
    blip = 0;
}

}
