#pragma once

#include "rescue/help.hpp"
#include "rescue/medic.hpp"
#include "world/mark.hpp"

#include <array>

namespace realdeath {

inline constexpr float remote_from_road = 100;

inline constexpr std::array<Paint, 28> helicopter_paints{{
    {"Police Maverick 1", "polmav", 0xEEC56AEB},
    {"Police Maverick 2", "polmav", 0x78E2871E},
    {"Police Maverick 3", "polmav", 0xFE2FBD2C},
    {"Police Maverick 4", "polmav", 0x6C9538C4},
    {"Police Maverick 5", "polmav", 0x3F2F2C27},
    {"Police Maverick 6", "polmav", 0x1C273A58},
    {"Police Maverick 7", "polmav", 0x54AE2B65},
    {"Police Maverick 8", "polmav", 0x22DBC7C1},
    {"Police Maverick 9", "polmav", 0x91367D67},
    {"Police Maverick 10", "polmav", 0x5582EBC7},
    {"Maverick 1", "maverick", 0xDBFA34A4},
    {"Maverick 2", "maverick", 0xE2BC5C92},
    {"Maverick 3", "maverick", 0x3D04423B},
    {"Maverick 4", "maverick", 0x780CCCC7},
    {"Maverick 5", "maverick", 0xC52F117E},
    {"Maverick 6", "maverick", 0x367E741B},
    {"Maverick 7", "maverick", 0xB33C7770},
    {"Maverick 8", "maverick", 0xC058A3CD},
    {"Maverick 9", "maverick", 0xA4C506C1},
    {"Maverick 10", "maverick", 0x4A6A1805},
    {"Maverick 11", "maverick", 0xEF0DC26A},
    {"Maverick 12", "maverick", 0x5B1F70EE},
    {"Maverick 13", "maverick", 0x9A9B2129},
    {"Maverick 14", "maverick", 0x19B0B415},
    {"Maverick 15", "maverick", 0xCA6E6A67},
    {"Maverick 16", "maverick", 0x16CEFE2E},
    {"Maverick 17", "maverick", 0x01472AA2},
    {"Maverick 18", "maverick", 0x3FA2A479},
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

    Step step() const { return at; }
    bool took_off() const { return flew; }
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
