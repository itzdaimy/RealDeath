#pragma once

#include "game/settings.hpp"
#include "rescue/admission.hpp"

#include <algorithm>
#include <ranges>

namespace realdeath {

struct Hospital {
    std::string_view name;
    std::optional<Spot> bed;
    std::optional<Spot> door;
};

inline constexpr std::array hospitals{
    Hospital{"Vice City Hospital", Spot{{-1075.74f, 958.43f, 13.50f}, 1.614f, true}, {}},
    Hospital{"Brooks Health Care", {}, Spot{{-1670.69f, -2259.84f, 6.06f}, 5.547f}},
    Hospital{"St. Vitus Medical Center", {}, Spot{{1026.33f, 2078.16f, 3.06f}, 3.185f, true}},
    Hospital{"Belville Hospital", {}, Spot{{-1416.05f, 2868.56f, 11.00f}, 3.189f}},
    Hospital{"Ambrosia Hospital", {}, Spot{{-2916.67f, 4487.53f, 23.51f}, 4.637f}},
    Hospital{"Key Lento Medical Offices", {}, Spot{{-2722.38f, -6127.39f, 4.90f}, 3.090f}},
    Hospital{"Capri Regional Medical Center", {}, Spot{{-6861.14f, -111.03f, 6.68f}, 4.080f}},
};

inline const Hospital* nearest_hospital(Vec3 from, const Settings& settings)
{
    auto open = hospitals | std::views::filter([&](const Hospital& one) { return settings.goes_to(one.name); });
    const auto nearest = std::ranges::min_element(open, {}, [&](const Hospital& one) { return flat_distance(from, (one.bed ? *one.bed : *one.door).place); });
    return nearest == open.end() ? nullptr : &*nearest;
}

}
