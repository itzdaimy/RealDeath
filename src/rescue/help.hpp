#pragma once

#include "rescue/medic.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace realdeath {

struct Paint {
    std::string_view name;
    std::string_view model;
    std::uint32_t preset;
};

struct Crew {
    NativeHandle car;
    Medic* pusher = nullptr;
    Medic* helper = nullptr;
    bool from_behind = false;
};

class Help {
public:
    virtual ~Help() = default;

    virtual void update(std::uint64_t now) = 0;
    virtual void dismiss() = 0;
    virtual bool take_along(NativeHandle passenger, int seat, std::uint64_t now) = 0;
    virtual Crew crew() = 0;
    virtual std::string_view name() const = 0;
    virtual bool here() const = 0;
    virtual bool treated() const = 0;
    virtual bool over() const = 0;
    virtual std::string describe() const = 0;
};

}
