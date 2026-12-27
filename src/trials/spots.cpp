#include "trials/spots.hpp"
#include "game/files.hpp"
#include "game/text.hpp"

#include <algorithm>
#include <charconv>
#include <optional>
#include <utility>

namespace realdeath {

namespace {

std::optional<float> number(std::string_view text)
{
    float value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc{} && end == text.data() + text.size() ? std::optional(value) : std::nullopt;
}

}

Spots::Spots(std::filesystem::path place) : file(std::move(place))
{
    const auto text = read_file(file);
    for (const auto row : split(text, '\n')) {
        const auto parts = split(row, '|');
        if (parts.size() != 7)
            continue;
        const auto x = number(parts[2]), y = number(parts[3]), z = number(parts[4]), heading = number(parts[5]);
        if (x && y && z && heading)
            put({std::string(parts[0]), parts[1] == "bed", {{*x, *y, *z}, *heading, parts[6] == "inside"}});
    }
}

const HospitalSpot* Spots::find(std::string_view hospital, bool bed) const
{
    const auto found = std::ranges::find_if(list, [&](const HospitalSpot& one) { return one.hospital == hospital && one.bed == bed; });
    return found == list.end() ? nullptr : &*found;
}

void Spots::put(HospitalSpot fresh)
{
    std::erase_if(list, [&](const HospitalSpot& old) { return old.hospital == fresh.hospital && old.bed == fresh.bed; });
    list.push_back(std::move(fresh));
}

bool Spots::save(HospitalSpot fresh)
{
    put(std::move(fresh));
    std::string text;
    for (const auto& [hospital, bed, spot] : list)
        text += hospital + (bed ? "|bed|" : "|door|") + fixed(spot.place.x, 2) + "|" + fixed(spot.place.y, 2) + "|" + fixed(spot.place.z, 2) + "|" +
                fixed(spot.heading, 3) + (spot.indoors ? "|inside" : "|outside") + "\n";
    return write_file(file, text);
}

}
