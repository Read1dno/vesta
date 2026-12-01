#pragma once


#include <algorithm>
#include <cmath>

namespace features::aimbot::flick
{
[[nodiscard]] inline float duration(const float degrees, const float speed) noexcept
{
    return std::clamp((0.05f + 0.032f * std::log2(1.0f + std::max(degrees, 0.0f) * 0.5f)) / std::max(speed, 0.05f),
                      0.05f, 0.6f);
}

[[nodiscard]] constexpr float minimum_jerk(const float t) noexcept
{
    return t * t * t * (10.0f + t * (-15.0f + 6.0f * t));
}

[[nodiscard]] constexpr float share(const float from, const float to) noexcept
{
    const auto left = 1.0f - minimum_jerk(from);
    return left > 1e-4f ? (minimum_jerk(to) - minimum_jerk(from)) / left : 1.0f;
}

[[nodiscard]] constexpr float increment(const float from, const float to) noexcept
{
    return minimum_jerk(to) - minimum_jerk(from);
}
}
