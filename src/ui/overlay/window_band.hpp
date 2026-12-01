#pragma once
#include <windows.h>

namespace ui::overlay_band
{
inline constexpr DWORD system_tools = 16;

struct created_window
{
    HWND window{};
    bool in_band{};
    DWORD error{};
};

[[nodiscard]] created_window create_window(DWORD ex_style, LPCWSTR window_class, LPCWSTR title, DWORD style, int x,
                                           int y, int width, int height, HINSTANCE instance) noexcept;
}
