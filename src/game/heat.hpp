#pragma once

#include <vise.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace realdeath {

bool heat_known(vise::Host host) noexcept;

class HeatRecords {
public:
    void inspect(std::uintptr_t begin, std::uintptr_t end) noexcept;
    int clear() noexcept;

private:
    struct Match {
        std::uintptr_t address;
        std::uint64_t header;
        std::uint64_t descriptor;
        std::uint64_t tier;
    };
    std::array<Match, 32> matches{};
    std::size_t count = 0;
    bool overflow = false;
};

class HeatSearch {
public:
    HeatSearch() noexcept;
    ~HeatSearch();

    bool start() noexcept;
    void cancel() noexcept;
    bool busy() const noexcept;
    bool running() const noexcept { return active; }
    int clear() noexcept;

private:
    struct Worker;
    std::unique_ptr<Worker> worker;
    bool active = false;
};

}
