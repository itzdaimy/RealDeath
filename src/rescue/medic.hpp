#pragma once

#include "world/people.hpp"

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace realdeath {

enum class Look : std::uint8_t { as_made, uniform, passer_by };
inline constexpr std::array<std::string_view, 3> look_names{"As made", "Own uniform", "Passer-by"};

inline constexpr float hurry = 2, stroll = 1;

inline constexpr std::uint64_t male_medic = 0x7462BBDCEB2B8C3B;
inline constexpr std::uint64_t female_medic = 0x8EB4DCF5D5E5A2D4;

struct Care {
    std::string_view name;
    std::uint32_t scenario;
};
inline constexpr std::array<Care, 3> cares{{{"Inspect the ground", 0x0E726ECF}, {"Kneel and inspect", 0x1A9338C9}, {"Just stand", 0}}};

struct Seat {
    NativeHandle car;
    int number = 0;
};

class Medic {
public:
    enum class Step : std::uint8_t { away, coming, dressing, ready, leaving_car, walking, treating, going, there, returning, boarding, done, failed };

    explicit Medic(World& world) : world(world) {}
    ~Medic() { dismiss(); }
    Medic(const Medic&) = delete;
    Medic& operator=(const Medic&) = delete;

    bool call(std::uint64_t model, Look look, Vec3 place, float heading, std::uint64_t now, Seat ride = {});
    void sit_in(NativeHandle car, int seat);
    void board(int seat, std::uint64_t now);
    void help(NativeHandle patient, Care care, float turn, std::uint64_t now);
    void go_to(Vec3 place, float speed, std::uint64_t now);
    void put_at(Vec3 place, float heading, std::uint64_t now);
    void keep_treating(bool on) { staying = on; }
    void send_back(std::uint64_t now);
    void update(std::uint64_t now);
    void dismiss();
    void leave_to_game();

    Step step() const { return at; }
    NativeHandle body() const { return world.entity(id); }
    const std::string& problem() const { return why; }
    bool treated() const { return helped; }
    bool finished() const { return at == Step::done || at == Step::failed; }
    std::string describe() const;

private:
    void enter(Step next, std::uint64_t now);
    void let_clothes_go();
    void fail(std::string reason);
    void dress(std::uint64_t now);
    void get_out(std::uint64_t now);
    void head_for_patient();
    void treat();
    void go_back(std::uint64_t now);

    World& world;
    World::Id id = 0;
    Step at = Step::away;
    Look look = Look::as_made;
    std::uint64_t model = 0;
    std::uint64_t since = 0;
    std::uint64_t next_walk = 0;
    std::uint64_t walk_time = 0;
    Clothes clothes;
    NativeHandle uniform;
    std::uint32_t outfit = 0;
    NativeHandle car;
    int seat = 0;
    NativeHandle patient;
    Care care;
    float turn = 0;
    bool helped = false;
    bool staying = false;
    std::optional<Vec3> errand;
    float pace = 1;
    Vec3 home;
    Vec3 spot;
    std::string why;
};

}
