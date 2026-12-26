#include "world/prompt.hpp"

#include <vise_game.hpp>

#include <cstddef>
#include <utility>

#include <windows.h>

namespace realdeath {

using namespace vise::natives;

bool HoldPrompt::connect()
{
    if (std::exchange(looked, true))
        return ui.has_value();
    using Connect = int(VISE_CALL*)(void*, std::uint32_t);
    const auto core = GetModuleHandleW(L"vise_core.dll");
    const auto get = core ? reinterpret_cast<Connect>(GetProcAddress(core, "vise_core_get_gameui_api")) : nullptr;
    vise_gameui_api_v1 table{};
    constexpr auto needed = offsetof(vise_gameui_api_v1, prompt_show_for) + sizeof(table.prompt_show_for);
    if (get && get(&table, sizeof(table)) && table.available && table.version == VISE_GAMEUI_API_VERSION && table.size >= needed &&
        table.prompt_show_for && table.prompt_hide)
        ui = table;
    return ui.has_value();
}

void HoldPrompt::show(const World& world, const std::string& text, std::int32_t hold_time, std::uint64_t now)
{
    if (now < next_look || !connect())
        return;
    next_look = now + 500;
    const auto handle = static_cast<std::int32_t>(id);
    if (id && world.game.read<bool>(HUD::_UI_PROMPT_IS_VALID, handle).value_or(false))
        return;
    hide();
    const auto result = ui->prompt_show_for(ui->ctx, text.c_str(), vise::game::joaat32("INPUT_CONTEXT_B"), &id);
    if (result != VISE_OK || !id) {
        id = 0;
        world.log("prompt: not shown, " + std::to_string(result));
        return;
    }
    world.game.run(HUD::UI_PROMPT_SET_HOLD_MODE, static_cast<std::int32_t>(id), hold_time);
    world.log("prompt: shown, " + text);
}

bool HoldPrompt::done(const World& world) const
{
    return id && world.game.read<bool>(HUD::_UI_PROMPT_HAS_HOLD_MODE_COMPLETED, static_cast<std::int32_t>(id)).value_or(false);
}

void HoldPrompt::hide()
{
    if (const auto old = std::exchange(id, 0))
        ui->prompt_hide(ui->ctx, old);
}

}
