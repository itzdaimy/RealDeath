#include "world/objective.hpp"

#include <utility>

namespace realdeath {

void Objective::show(const World& world, const std::string& text, std::uint64_t now)
{
    if (text.empty())
        return hide(world);
    if ((id && text == shown) || now < next_try)
        return;
    const auto native = world.game.named("VISE::_SHOW_OBJECTIVE");
    id = native ? world.game.read<std::uint32_t>(native, text.c_str(), 0).value_or(0) : 0;
    shown = text;
    next_try = now + (id ? 0 : 1000);
}

void Objective::hide(const World& world)
{
    if (const auto old = std::exchange(id, 0))
        if (const auto native = world.game.named("VISE::_CLEAR_OBJECTIVE"))
            world.game.run(native, old);
}

}
