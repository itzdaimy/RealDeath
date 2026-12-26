#pragma once

#include "trials/menu.hpp"

namespace realdeath {

class Tests {
public:
    Tests(World& world, Death& death, const std::string& version);
    ~Tests();
    Tests(const Tests&) = delete;
    Tests& operator=(const Tests&) = delete;

    bool busy() const { return menu.is_open() || bench.running(); }
    bool tick(const std::optional<Held>& held, std::uint64_t now);
    void stop();

private:
    World& world;
    TestStage stage;
    Bench bench;
    Menu menu;
    Panel panel;
    Buttons buttons;
    vise_handle_t hud{};
    bool drawing = false;
    bool menu_key = false;
};

}
