#pragma once

#include <ui/menu/internal.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace ui::menu::detail
{

enum class glyph : std::uint8_t
{
    none,
    import,
    folder,
    script,
    shield,
    more,
};

enum class tone : std::uint8_t
{
    normal,
    accent,
    danger,
};

void draw_glyph(ImDrawList* draw, glyph icon, ImVec2 center, ImU32 color);

void library_workspace(const char* id, const char* title, const char* description, glyph icon, callback_ref body,
                       float actions_width, callback_ref actions);
void library_list_heading(const char* label, std::size_t count);

[[nodiscard]] float small_button_width(const char* label, glyph icon);
bool small_button(const char* id, glyph icon, const char* label, tone kind = tone::normal);

bool pill_button(const char* id, const char* label, float width, tone kind = tone::normal, float height = 30.0f);

bool hint_input(const char* id, const char* hint, char* buffer, std::size_t size, float width,
                ImGuiInputTextFlags flags = 0);

struct menu_action
{
    const char* label{};
    tone kind{tone::normal};
    bool confirm{};
};

int action_menu(const char* id, std::span<const menu_action> actions);

void tile_background(ImDrawList* draw, ImVec2 min, ImVec2 max, float hover, bool active);

struct feedback
{
    std::string key{};
    const char* text{""};
    bool failed{};
    std::chrono::steady_clock::time_point at{};

    void raise(std::string target, const char* english, const bool failure)
    {
        key = std::move(target);
        text = english;
        failed = failure;
        at = std::chrono::steady_clock::now();
    }
    [[nodiscard]] bool visible_for(const std::string_view target) const
    {
        return key == target && std::chrono::steady_clock::now() - at < std::chrono::milliseconds(2500);
    }
    [[nodiscard]] ImVec4 color() const
    {
        return failed ? ImVec4{1.0f, 0.42f, 0.45f, 1.0f} : ImVec4{0.42f, 0.86f, 0.58f, 1.0f};
    }
};

void draw_config_library();
void draw_script_library();
}
