#pragma once

#include "world/world.hpp"

#include <array>
#include <string_view>

namespace realdeath {

enum class View : std::uint8_t { by_game, by_mod, behind };
inline constexpr std::array<std::string_view, 3> view_names{"Your eyes, the game's", "Your eyes, the mod's", "From behind"};

class Eyes {
public:
    explicit Eyes(const World& world) : world(world) {}
    ~Eyes() { close(); }
    Eyes(const Eyes&) = delete;
    Eyes& operator=(const Eyes&) = delete;

    void open(NativeHandle who, View wanted);
    void update();
    void close();
    bool ready() const;
    void use_own();

private:
    Vec3 head() const;

    const World& world;
    NativeHandle person;
    View view = View::behind;
    std::int32_t camera = -1;
    bool had_it = false;
    int held = 0;
    int lost = 0;
};

}
