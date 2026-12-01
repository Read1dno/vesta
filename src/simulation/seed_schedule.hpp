#pragma once
#include <chrono>
namespace simulation::seed_schedule
{
[[nodiscard]] constexpr std::chrono::microseconds poll_interval(bool pending, bool active) noexcept
{
    return std::chrono::microseconds(pending ? 500 : active ? 1000 : 2000);
}
}
