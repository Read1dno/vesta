#pragma once

#include <cstdint>

namespace game
{
inline constexpr std::uintptr_t k_lowest_user_address = 0x10000;
inline constexpr std::uintptr_t k_highest_user_address = 0x00007fffffffffff;

[[nodiscard]] constexpr bool is_user_pointer(const std::uintptr_t value) noexcept
{
    return value >= k_lowest_user_address && value <= k_highest_user_address;
}
}
