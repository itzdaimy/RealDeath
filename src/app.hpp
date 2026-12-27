#pragma once

#include "dev.hpp"
#include "game/settings.hpp"
#include "input/controller.hpp"
#include "rescue/rescue.hpp"

namespace realdeath {

class App {
public:
    App(vise::Host host, const std::string& version);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    void tick(std::uint64_t now);

private:
    void watch_save();

    World world;
    Settings settings{Settings::place()};
    Death death;
    Rescue rescue{world, death, settings};
    Tests tests;
    Controller controller;
    std::optional<std::uint64_t> save;
};

}
