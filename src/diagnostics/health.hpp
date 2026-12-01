#pragma once

#include <diagnostics/readiness.hpp>

#include <atomic>

namespace diagnostics
{
struct subsystem_health
{
    readiness::channel geometry{};
    readiness::channel scripting{};
    readiness::channel overlay{};
    std::atomic<bool> previous_session_crashed{};
};

[[nodiscard]] inline subsystem_health& health() noexcept
{
    static subsystem_health value{};
    return value;
}
}
