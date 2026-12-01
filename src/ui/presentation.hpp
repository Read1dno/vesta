#pragma once

namespace ui
{
class overlay_t;
class menu_t;

void bind_presentation(overlay_t& overlay, menu_t& menu) noexcept;
[[nodiscard]] overlay_t& bound_overlay() noexcept;
[[nodiscard]] menu_t& bound_menu() noexcept;
}
