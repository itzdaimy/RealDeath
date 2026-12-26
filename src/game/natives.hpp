#pragma once

#include <vise_game.hpp>
#include <vise_natives.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace realdeath {

class Game {
public:
    explicit Game(vise::Host host) noexcept : host(host) {}

    template <typename... Args>
    bool run(std::uint64_t native, const Args&... args) const noexcept
    {
        vise::NativeCall call;
        return invoke(native, call, args...);
    }

    template <typename T, typename... Args>
    std::optional<T> read(std::uint64_t native, const Args&... args) const noexcept
    {
        vise::NativeCall call;
        if (!invoke(native, call, args...) || !call.ctx.return_count)
            return std::nullopt;
        return vise::game::NativeInvoker::read_return<T>(call);
    }

    std::uint64_t named(std::string_view name) const noexcept
    {
        std::uint64_t native = 0;
        return host.resolve_native_name(name, &native) == VISE_OK ? native : 0;
    }

    bool exists(vise::NativeHandle entity) const noexcept
    {
        return entity.valid() && read<bool>(vise::natives::ENTITY::DOES_ENTITY_EXIST, entity).value_or(false);
    }

private:
    template <typename... Args>
    bool invoke(std::uint64_t native, vise::NativeCall& call, const Args&... args) const noexcept
    {
        return (vise::game::NativeInvoker::push_arg(call, args) && ...) && host.invoke_native(native, call) == VISE_OK;
    }

    vise::Host host;
};

}
