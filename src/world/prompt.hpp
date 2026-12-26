#pragma once

#include "world/world.hpp"

#include <vise/game_ui.hpp>

#include <optional>
#include <string>

namespace realdeath {

class HoldPrompt {
public:
    void show(const World& world, const std::string& text, std::int32_t hold_time, std::uint64_t now);
    bool done(const World& world) const;
    void hide();
    bool on() const { return id != 0; }

private:
    bool connect();

    std::optional<vise_gameui_api_v1> ui;
    std::uint32_t id = 0;
    std::uint64_t next_look = 0;
    bool looked = false;
};

}
