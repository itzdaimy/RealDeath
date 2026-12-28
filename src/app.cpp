#include "app.hpp"
#include "game/save.hpp"

#include <utility>

namespace realdeath {

App::App(vise::Host host, const std::string& version) : world(host), tests(world, death, version)
{
    const auto open = std::ranges::count_if(hospitals, [&](const Hospital& one) { return settings.goes_to(one.name); });
    world.log(std::string("settings: hospital ") + (settings.hospital() ? "on" : "off") + ", stretcher " + (settings.stretcher() ? "on" : "off") + ", " + std::to_string(open) + " of " +
              std::to_string(hospitals.size()) + " to go to");
}

App::~App()
{
    tests.stop();
    rescue.stop();
    world.leave_now();
}

void App::tick(std::uint64_t now)
{
    watch_save();
    const auto held = tests.busy() || rescue.can_skip() ? controller.read(now) : std::nullopt;
    const bool skip_held = held && !tests.busy() && (*held)[static_cast<std::size_t>(Button::back)];
    death.update(world, now);
    if (tests.tick(held, now))
        rescue.stop();
    else
        rescue.update(skip_held, now);
    world.tick(now);
}

void App::watch_save()
{
    const auto number = save_number();
    if (!number || save == number)
        return;
    if (std::exchange(save, number)) {
        world.log("a save was loaded, everything is stopped");
        tests.stop();
        rescue.stop();
        world.remove_everything();
    }
}

}
