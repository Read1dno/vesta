#pragma once
#include <cstdint>

namespace game::detail
{
[[nodiscard]] constexpr bool is_view_subject(std::uintptr_t candidate, bool alive,
                                              std::uintptr_t own_pawn, std::uintptr_t observer_target) noexcept
{
    return candidate && (candidate == own_pawn || (!alive && candidate == observer_target));
}
}
