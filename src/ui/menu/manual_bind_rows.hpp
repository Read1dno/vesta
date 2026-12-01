#pragma once

#include <config/game_controls.hpp>
#include <array>
#include <span>

namespace ui::menu
{
struct manual_bind_row
{
    const char* label;
    int config::game_controls::* value;
    bool keyboard_only = true;
};

inline constexpr std::array movement_bind_rows{
    manual_bind_row{"Forward", &config::game_controls::forward},
    manual_bind_row{"Back", &config::game_controls::back},
    manual_bind_row{"Left", &config::game_controls::left},
    manual_bind_row{"Right", &config::game_controls::right},
    manual_bind_row{"Walk", &config::game_controls::walk},
    manual_bind_row{"Duck", &config::game_controls::duck},
    manual_bind_row{"Jump", &config::game_controls::jump},
};
inline constexpr std::array action_bind_rows{
    manual_bind_row{"Attack", &config::game_controls::attack, false},
    manual_bind_row{"Secondary Attack", &config::game_controls::attack2, false},
    manual_bind_row{"Use", &config::game_controls::use},
    manual_bind_row{"Reload Weapon", &config::game_controls::reload},
    manual_bind_row{"Buy Menu", &config::game_controls::buy_menu},
};

[[nodiscard]] constexpr int displayed_bind_key(int key) noexcept
{
    switch (key)
    {
        case VK_SHIFT: return VK_LSHIFT;
        case VK_CONTROL: return VK_LCONTROL;
        case VK_MENU: return VK_LMENU;
        default: return key;
    }
}

[[nodiscard]] constexpr const char* first_shared_bind(const config::game_controls& controls,
                                                     const manual_bind_row& row) noexcept
{
    const int key = displayed_bind_key(controls.*row.value);
    if (!key)
        return nullptr;
    for (const std::span<const manual_bind_row> group :
         {std::span<const manual_bind_row>{movement_bind_rows}, std::span<const manual_bind_row>{action_bind_rows}})
        for (const auto& other : group)
            if (other.value != row.value && displayed_bind_key(controls.*other.value) == key)
                return other.label;
    return nullptr;
}
}
