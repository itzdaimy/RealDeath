#pragma once

#include "rescue/truce.hpp"
#include "world/fade.hpp"

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace realdeath {

struct Spot {
    Vec3 place;
    float heading = 0;
    bool indoors = false;
};

struct Rest {
    std::string_view name;
    std::uint32_t scenario;
};

inline constexpr std::array<Rest, 6> rests{{
    {"Passed out on the ground", 0x25ABA0AF},
    {"Asleep on a bench", 0x382DEFF5},
    {"Passed out on a bench", 0x558C9C86},
    {"Asleep with a pillow", 0xCFA764BC},
    {"Sunbathing on a chair", 0xAED6A34C},
    {"Sunbathing on the ground", 0xB8843E57},
}};

std::optional<std::int32_t> interior_at(const World& world, Vec3 place);

class Admission {
public:
    enum class Step : std::uint8_t { away, darkening, loading, settling, lying, rising, done };

    struct Order {
        std::optional<Spot> bed;
        Spot door;
        Rest rest = rests[0];
    };

    Admission(World& world, Fade& fade) : world(world), fade(fade), truce(world) {}

    void start(const Order& wanted, std::uint64_t now);
    void update(std::uint64_t now);
    void stop();

    Step step() const { return at; }
    bool busy() const { return at != Step::away && at != Step::done; }
    bool in_bed() const { return lying_down; }
    bool left_alone() const { return truce.on(); }
    std::string describe() const;

private:
    void enter(Step next, std::uint64_t now);
    void load(const Spot& spot, std::uint64_t now);
    bool loaded(std::uint64_t now);
    void arrive(std::uint64_t now);
    void finish_loading();
    void let_go();
    void look_down() const;

    World& world;
    Fade& fade;
    Truce truce;
    Order order;
    Spot goal;
    NativeHandle person;
    std::optional<std::int32_t> interior;
    Step at = Step::away;
    std::uint64_t since = 0;
    std::uint64_t quiet_until = 0;
    bool lying_down = false;
    bool focused = false;
};

}
