#pragma once

#include "rescue/help.hpp"
#include "rescue/medic.hpp"
#include "world/mark.hpp"

#include <array>
#include <optional>

namespace realdeath {

inline constexpr std::array<Paint, 8> paints{{
    {"Declasse 1", "ambulance", 0x7F996E99},
    {"Declasse 2", "ambulance", 0xEAADF9E2},
    {"Declasse 3", "ambulance", 0x2AB73B9F},
    {"Declasse 4", "ambulance", 0xD23AC207},
    {"Declasse 5", "ambulance", 0x92E0E465},
    {"Declasse 6", "ambulance", 0x6E1A9B59},
    {"Interstate 1", "ambulance2", 0x36C1059E},
    {"Interstate 2", "ambulance2", 0xFA358EC9},
}};

class Ambulance : public Help {
public:
    enum class Step : std::uint8_t { away, coming, boarding, driving, helping, leaving, gone, failed };

    struct Order {
        Paint paint;
        Look look = Look::as_made;
        float away = 100;
    };

    explicit Ambulance(World& world) : world(world), driver(world), medic(world) {}
    ~Ambulance() override { dismiss(); }

    bool call(NativeHandle patient, const Order& order, std::uint64_t now);
    void update(std::uint64_t now) override;
    void dismiss() override;
    bool take_along(NativeHandle passenger, int seat, std::uint64_t now) override;
    void call_off(std::uint64_t now);

    Step step() const { return at; }
    const Medic& helper() const { return medic; }
    Crew crew() override { return {world.entity(id), &driver, &medic, true}; }
    std::string_view name() const override { return "ambulance"; }
    bool here() const override { return at == Step::helping; }
    bool treated() const override { return driver.treated() || medic.treated(); }
    bool over() const override { return at == Step::leaving || at == Step::gone || at == Step::failed; }
    bool taking_long(std::uint64_t now) const;
    float left() const;
    std::string describe() const override;

private:
    void enter(Step next, std::uint64_t now);
    void fail(std::string reason);
    void bring_crew(std::uint64_t now);
    void drive(std::uint64_t now);
    void set_off(std::uint64_t now);
    void head_for_patient();
    void siren(bool on);
    void stop_here();
    void ask_again(float away);
    void leave(std::uint64_t now);

    World& world;
    World::Id id = 0;
    Medic driver;
    Medic medic;
    Mark mark;
    Order order;
    NativeHandle patient;
    Vec3 target;
    Step at = Step::away;
    std::uint64_t since = 0;
    std::uint64_t next_look = 0;
    std::uint64_t next_line = 0;
    std::uint64_t called = 0;
    std::uint64_t closer_since = 0;
    float closest = 0;
    float started_at = 0;
    bool stopping = false;
    bool asked = false;
    bool painted = false;
    bool carrying = false;
    std::string why;
};

}
