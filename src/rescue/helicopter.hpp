#pragma once

#include "rescue/help.hpp"
#include "rescue/medic.hpp"
#include "world/mark.hpp"

#include <array>

namespace realdeath {

inline constexpr float remote_from_road = 100;

inline constexpr std::array<Paint, 9> helicopter_paints{{
    {"Swift 5", "swift", 0x158960E7},
    {"Swift 1", "swift", 0x779C2DD0},
    {"Swift 2", "swift", 0x90C2BD62},
    {"Swift 3", "swift", 0x1AA57D77},
    {"Swift 4", "swift", 0x4F190A77},
    {"Swift 6", "swift", 0x718CAB64},
    {"Swift 7", "swift", 0x2DE7B0D9},
    {"Swift 8", "swift", 0x80CB55BA},
    {"Police Maverick 1", "polmav", 0xEEC56AEB},
}};

enum class Landing : std::uint8_t { by_pilot, by_mod };
inline constexpr std::array<std::string_view, 2> landing_names{"The pilot", "The mod"};

class Helicopter : public Help {
public:
    enum class Step : std::uint8_t { away, coming, boarding, flying, helping, leaving, gone, failed };

    struct Order {
        Paint paint = helicopter_paints[0];
        Look look = Look::uniform;
        float away = 300;
        Landing landing = Landing::by_pilot;
    };

    explicit Helicopter(World& world) : world(world), pilot(world), medic(world), helper(world) {}
    ~Helicopter() override { dismiss(); }

    bool call(NativeHandle patient, const Order& order, std::uint64_t now);
    void update(std::uint64_t now) override;
    void dismiss() override;
    bool take_along(NativeHandle passenger, int seat, std::uint64_t now) override;

    Step step() const { return at; }
    bool took_off() const { return flew; }
    Crew crew() override { return {world.entity(id), &helper, &medic, false}; }
    std::string_view name() const override { return "helicopter"; }
    bool here() const override { return at == Step::helping; }
    bool treated() const override { return medic.treated() || helper.treated(); }
    bool over() const override { return at == Step::leaving || at == Step::gone || at == Step::failed; }
    std::string describe() const override;

private:
    void enter(Step next, std::uint64_t now);
    void fail(std::string reason);
    void hold();
    void bring_crew(std::uint64_t now);
    void set_off(std::uint64_t now);
    void fly(Vec3 to, int mission, float speed);
    void head_for_spot();
    void approach(std::uint64_t now);
    void lower(Vec3 place, float height);
    void touch_down(Vec3 place, float height, std::uint64_t now);
    void leave(std::uint64_t now);
    float height() const;
    int medic_seat() const;

    World& world;
    World::Id id = 0;
    Medic pilot;
    Medic medic;
    Medic helper;
    Mark mark;
    Order order;
    NativeHandle patient;
    Vec3 start;
    Vec3 spot;
    Step at = Step::away;
    std::uint64_t since = 0;
    std::uint64_t next_line = 0;
    std::uint64_t called = 0;
    std::uint64_t closer_since = 0;
    std::uint64_t still_since = 0;
    float closest = 0;
    float still_at = 0;
    bool held = false;
    bool lowering = false;
    bool flew = false;
    std::string why;
};

}
