#pragma once

#include "rescue/ambulance.hpp"
#include "rescue/death.hpp"
#include "rescue/down.hpp"
#include "rescue/skip.hpp"
#include "trials/spots.hpp"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace realdeath {

struct TestStage {
    World& world;
    const Death& death;
    Spots spots;
    bool skip_held = false;
    Look look = Look::uniform;
    std::size_t care = 0;
    std::size_t paint = 0;
};

struct Knob {
    std::string label;
    std::string value;
};

class Trial {
public:
    explicit Trial(TestStage& stage) : stage(stage), world(stage.world) {}
    virtual ~Trial() = default;
    Trial(const Trial&) = delete;
    Trial& operator=(const Trial&) = delete;

    virtual std::string_view name() const = 0;
    virtual std::string_view steps() const = 0;
    virtual void start(std::uint64_t now) = 0;
    virtual std::string update(std::uint64_t now) = 0;
    virtual std::string goal() const = 0;
    virtual void stop() {}
    virtual std::vector<Knob> knobs() const { return {}; }
    virtual void turn(std::size_t, int) {}
    virtual std::optional<float> bar() const { return std::nullopt; }

protected:
    TestStage& stage;
    World& world;
};

using Trials = std::vector<std::unique_ptr<Trial>>;

std::unique_ptr<Trial> watch_trial(TestStage& stage);
std::unique_ptr<Trial> revive_trial(TestStage& stage);
std::unique_ptr<Trial> down_trial(TestStage& stage);
std::unique_ptr<Trial> catch_trial(TestStage& stage);
std::unique_ptr<Trial> medic_trial(TestStage& stage);
std::unique_ptr<Trial> ambulance_trial(TestStage& stage);
std::unique_ptr<Trial> who_trial(TestStage& stage);
std::unique_ptr<Trial> paint_trial(TestStage& stage);
std::unique_ptr<Trial> helicopter_trial(TestStage& stage);
std::unique_ptr<Trial> skip_trial(TestStage& stage);
std::unique_ptr<Trial> ride_trial(TestStage& stage);
std::unique_ptr<Trial> spots_trial(TestStage& stage);
std::unique_ptr<Trial> room_trial(TestStage& stage);
std::unique_ptr<Trial> stretcher_trial(TestStage& stage);

Trials all_trials(TestStage& stage);

template <typename T>
void cycle(T& value, std::size_t count, int way)
{
    value = static_cast<T>((static_cast<std::size_t>(value) + count + static_cast<std::size_t>(way > 0 ? 1 : count - 1)) % count);
}

class Killer {
public:
    void start(bool by_itself, std::uint64_t now, std::uint64_t warning = 4'000);
    void update(const TestStage& stage, std::uint64_t now);
    std::string words(const TestStage& stage, std::uint64_t now) const;

private:
    std::uint64_t at = 0;
    int tries = 0;
};

}
