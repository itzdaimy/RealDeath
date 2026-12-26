#pragma once

#include "dev.hpp"
#include "input/controller.hpp"
#include "rescue/rescue.hpp"

namespace realdeath {

class App {
public:
    App(vise::Host host, const std::string& version) : world(host), tests(world, death, version) {}
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    void tick(std::uint64_t now);

private:
    void watch_save();

    World world;
    Death death;
    Rescue rescue{world, death};
    Tests tests;
    Controller controller;
    std::optional<std::uint64_t> save;
};

}
