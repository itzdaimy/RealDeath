#pragma once

#include "trials/trial.hpp"
#include "world/objective.hpp"

#include <filesystem>

namespace realdeath {

class Bench {
public:
    enum class Verdict : std::uint8_t { none, right, wrong };

    Bench(TestStage& stage, Death& death, std::filesystem::path file, std::string version);

    std::size_t size() const { return trials.size(); }
    Trial& operator[](std::size_t index) const { return *trials[index]; }
    Verdict verdict(std::size_t index) const { return verdicts[index]; }
    std::optional<std::size_t> running() const { return current; }
    const std::string& line() const { return said; }

    bool start(std::size_t index, std::uint64_t now);
    void judge(bool right);
    void stop();
    void tick(std::uint64_t now);

private:
    void save() const;

    TestStage& stage;
    Death& death;
    std::filesystem::path file;
    std::string version;
    Trials trials;
    std::vector<Verdict> verdicts;
    std::optional<std::size_t> current;
    std::string said;
    Objective objective;
};

}
