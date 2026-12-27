#include "trials/tests.hpp"
#include "game/files.hpp"
#include "input/controller.hpp"

#include <utility>

namespace realdeath {

Tests::Tests(World& world, Death& death, const std::string& version)
    : world(world), stage{world, death, Spots(data_folder() / L"spots.txt")}, bench(stage, death, data_folder() / L"tests.txt", version), menu(bench, version)
{
    drawing = world.host.register_hud(Panel::draw, &panel, &hud) == VISE_OK;
    world.log(drawing ? "test build, F6 opens the tests" : "test build, but the test menu can't draw on the screen");
}

Tests::~Tests()
{
    if (drawing)
        world.host.unregister_hud(hud);
    bench.stop();
}

bool Tests::tick(const std::optional<Held>& held, std::uint64_t now)
{
    const bool key = key_down(VK_F6);
    if (key && !std::exchange(menu_key, key)) {
        menu.toggle();
        buttons.reset();
    }
    menu_key = key;

    stage.skip_held = !menu.is_open() && held && (*held)[static_cast<std::size_t>(Button::back)];
    if (menu.is_open()) {
        block_everything(world.game);
        if (held)
            if (const auto button = buttons.poll(*held, now))
                menu.press(*button, now);
    }
    bench.tick(now);
    if (auto sheet = menu.sheet())
        panel.show(std::move(*sheet));
    else
        panel.hide();
    return bench.running().has_value();
}

void Tests::stop()
{
    menu.close();
    bench.stop();
}

}
