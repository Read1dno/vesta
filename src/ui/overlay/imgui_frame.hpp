#pragma once

#include <imgui.h>

#include <windows.h>

namespace ui::imgui_frame
{
inline void begin(const float width, const float height) noexcept
{
    static LARGE_INTEGER frequency{}, previous{};
    if (frequency.QuadPart == 0)
    {
        ::QueryPerformanceFrequency(&frequency);
        ::QueryPerformanceCounter(&previous);
    }
    LARGE_INTEGER now{};
    ::QueryPerformanceCounter(&now);
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(width, height);
    io.DeltaTime = static_cast<float>(now.QuadPart - previous.QuadPart) / static_cast<float>(frequency.QuadPart);
    previous = now;
}
}
