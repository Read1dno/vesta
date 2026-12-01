#pragma once

#include <algorithm>
#include <array>

namespace ui::menu
{

struct point
{
    float x;
    float y;
};

[[nodiscard]] constexpr std::array<point, 3> chevron() noexcept
{
    return {{{-4.0f, -1.5f}, {0.0f, 2.5f}, {4.0f, -1.5f}}};
}

struct popup_rect
{
    float x, y, width, height;
};

[[nodiscard]] constexpr popup_rect dropdown_bounds(point anchor_min, point anchor_max, point bounds_min,
                                                    point bounds_max, float width, float height) noexcept
{
    const auto left = bounds_min.x + 8.0f;
    const auto top = bounds_min.y + 8.0f;
    const auto right = std::max(left + 1.0f, bounds_max.x - 8.0f);
    const auto bottom = std::max(top + 1.0f, bounds_max.y - 8.0f);
    const auto below = std::clamp(anchor_max.y + 4.0f, top, bottom);
    const auto above = std::clamp(anchor_min.y - 4.0f, top, bottom);
    const auto room_below = bottom - below;
    const auto room_above = above - top;
    const bool open_down = height <= room_below || room_below >= room_above;
    const auto available = open_down ? room_below : room_above;
    width = std::clamp(width, 1.0f, right - left);
    height = std::clamp(height, 1.0f, std::max(1.0f, available));
    return {std::clamp(anchor_max.x - width, left, right - width),
            std::clamp(open_down ? below : above - height, top, bottom - height), width, height};
}

[[nodiscard]] inline float fit_popup(float requested, float lower, float upper) noexcept
{
    return std::clamp(requested, lower, std::max(lower, upper));
}

}
