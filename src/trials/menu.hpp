#pragma once

#include "input/buttons.hpp"
#include "trials/panel.hpp"
#include "trials/bench.hpp"

namespace realdeath {

class Menu {
public:
    Menu(Bench& bench, std::string version) : bench(bench), version(std::move(version)) {}

    void toggle();
    void close() { open = false; }
    bool is_open() const { return open; }
    void press(Button button, std::uint64_t now);
    std::optional<Sheet> sheet() const;

private:
    Sheet list() const;
    Sheet page(std::size_t test) const;
    Sheet progress(std::size_t test) const;
    std::size_t rows() const;
    void select(std::uint64_t now);

    Bench& bench;
    std::string version;
    std::optional<std::size_t> test;
    std::size_t row = 0;
    bool open = false;
};

}
