#include "game/save.hpp"

#include <vise/game_ui.hpp>

#include <cstddef>

#include <windows.h>

namespace realdeath {

std::optional<std::uint64_t> save_number()
{
    using Connect = int(VISE_CALL*)(void*, std::uint32_t);
    const auto core = GetModuleHandleW(L"vise_core.dll");
    const auto connect = core ? reinterpret_cast<Connect>(GetProcAddress(core, "vise_core_get_gameui_api")) : nullptr;
    vise_gameui_api_v1 api{};
    if (!connect || !connect(&api, sizeof(api)) || !api.available || api.version != VISE_GAMEUI_API_VERSION ||
        api.size < offsetof(vise_gameui_api_v1, save_data_get) + sizeof(api.save_data_get) || !api.save_data_get)
        return std::nullopt;
    std::uint64_t number = 0;
    std::uint32_t size = 0;
    std::int32_t present = 0;
    char data[16];
    if (api.save_data_get(api.ctx, "RealDeath", &number, data, sizeof(data), &size, &present) != VISE_OK)
        return std::nullopt;
    return number;
}

}
