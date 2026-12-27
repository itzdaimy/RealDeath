#include "app.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <memory>
#include <utility>

namespace {

struct Session {
    vise::Host host;
    vise_handle_t tick{};
    std::unique_ptr<realdeath::App> app;
    std::uint64_t seen{};
    std::uint64_t played = 1'000;
};

Session session;

void VISE_CALL on_tick(void*, double)
{
    if (!session.app)
        return;
    try {
        constexpr std::uint64_t longest_frame = 250;
        const auto clock = std::chrono::steady_clock::now().time_since_epoch();
        const std::uint64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(clock).count();
        session.played += std::min(now - std::exchange(session.seen, now), longest_frame);
        session.app->tick(session.played);
    } catch (const std::exception& error) {
        session.host.log(VISE_LOG_ERROR, std::string("RealDeath: stopped, ") + error.what());
        session.app.reset();
    }
}

bool right_game(vise::Host host)
{
    vise_target_image_info_v1 target{};
    return host.target_image(&target) == VISE_OK && vise::view(target.build) == REALDEATH_GAME_BUILD;
}

}

VISE_PLUGIN_ENTRY(const vise_host_api_v1* api, vise_plugin_info_v1* info)
{
    const vise::Host host(api);
    if (const auto status = host.check(); status != VISE_OK)
        return status;
    if (session.host)
        return VISE_ERR_ALREADY_REGISTERED;
    if (const auto status = vise::fill_info(info, "RealDeath", REALDEATH_VERSION, "Daimy"); status != VISE_OK)
        return status;

    const bool in_game = host.has_natives();
    if (in_game && !right_game(host)) {
        host.log(VISE_LOG_ERROR, "RealDeath: needs GTA VI build " REALDEATH_GAME_BUILD);
        return VISE_ERR_NOT_SUPPORTED;
    }
    if (const auto status = host.register_tick(on_tick, nullptr, &session.tick); status != VISE_OK)
        return status;
    session.host = host;
    if (in_game)
        session.app = std::make_unique<realdeath::App>(host, REALDEATH_VERSION);
    host.log(VISE_LOG_INFO, std::string("RealDeath: loaded") + (in_game ? "" : " without the game") + ", v" REALDEATH_VERSION);
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* api)
{
    if (!api || session.host.get() != api)
        return;
    session.host.unregister_tick(session.tick);
    session.app.reset();
    session.host = {};
}
