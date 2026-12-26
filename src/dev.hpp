#pragma once

#if REALDEATH_DEV

#include "trials/tests.hpp"

#else

#include "input/buttons.hpp"
#include "rescue/death.hpp"

namespace realdeath {

struct Tests {
    Tests(World&, Death&, const std::string&) {}
    bool busy() const { return false; }
    bool tick(const std::optional<Held>&, std::uint64_t) { return false; }
    void stop() {}
};

}

#endif
