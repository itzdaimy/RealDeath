#pragma once

#include "rescue/admission.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace realdeath {

struct HospitalSpot {
    std::string hospital;
    bool bed = false;
    Spot spot;

    std::string name() const { return hospital + (bed ? ", bed" : ", door"); }
};

class Spots {
public:
    explicit Spots(std::filesystem::path place);

    bool save(HospitalSpot fresh);
    const HospitalSpot* find(std::string_view hospital, bool bed) const;
    const std::vector<HospitalSpot>& all() const { return list; }

private:
    void put(HospitalSpot fresh);

    std::filesystem::path file;
    std::vector<HospitalSpot> list;
};

}
