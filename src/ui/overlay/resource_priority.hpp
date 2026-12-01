#pragma once
#include <algorithm>

namespace ui
{
enum class resource_priority : int
{
    game_first = 0,
    balanced = 1,
    overlay_first = 2,
};
inline constexpr int k_resource_priority_count = 3;

[[nodiscard]] constexpr resource_priority to_resource_priority(const int value) noexcept
{
    return static_cast<resource_priority>(std::clamp(value, 0, k_resource_priority_count - 1));
}

enum class cpu_class_rank : int
{
    idle = 0,
    below_normal = 1,
    normal = 2,
    above_normal = 3,
    high = 4,
};

struct cpu_priority_plan
{
    cpu_class_rank priority_class{cpu_class_rank::normal};
    bool disable_power_throttling{};
    bool raise_render_thread{};
};

[[nodiscard]] constexpr cpu_priority_plan plan_cpu_priority(const resource_priority level,
                                                            const cpu_class_rank game) noexcept
{
    const auto game_rank = static_cast<int>(game);
    switch (level)
    {
        case resource_priority::game_first:
            return {
                static_cast<cpu_class_rank>(std::max(game_rank - 1, static_cast<int>(cpu_class_rank::below_normal))),
                false, false};
        case resource_priority::overlay_first:
            return {static_cast<cpu_class_rank>(std::min(game_rank + 1, static_cast<int>(cpu_class_rank::high))), true,
                    true};
        case resource_priority::balanced:
        default:
            return {static_cast<cpu_class_rank>(std::clamp(game_rank, static_cast<int>(cpu_class_rank::below_normal),
                                                           static_cast<int>(cpu_class_rank::high))),
                    true, false};
    }
}

enum class gpu_scheduling_class : int
{
    idle = 0,
    below_normal = 1,
    normal = 2,
    above_normal = 3,
    high = 4,
};

struct gpu_priority_plan
{
    gpu_scheduling_class scheduling_class{gpu_scheduling_class::normal};
    int thread_priority{};
};

[[nodiscard]] constexpr gpu_priority_plan plan_gpu_priority(const resource_priority level) noexcept
{
    switch (level)
    {
        case resource_priority::balanced:
            return {gpu_scheduling_class::normal, 0};
        case resource_priority::overlay_first:
            return {gpu_scheduling_class::high, 7};
        case resource_priority::game_first:
        default:
            return {gpu_scheduling_class::normal, -2};
    }
}
}
