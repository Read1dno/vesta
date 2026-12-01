#pragma once


#include <windows.h>

#include <platform/windows/process.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace game::panorama
{
inline constexpr std::uint32_t k_scan_chunk{1024};
inline constexpr std::uint32_t k_max_capacity{1u << 20};

struct panel_header
{
    std::uintptr_t vtable{};
    std::uintptr_t client{};
    std::uintptr_t id{};
    std::uintptr_t parent{};
};

struct registry_entry
{
    std::array<std::byte, 0x10> metadata{};
    std::uintptr_t panel{};
    std::uintptr_t generation{};
};

static_assert(sizeof(registry_entry) == 0x20);

struct panel_class_storage
{
    std::uint32_t count{};
    std::uint32_t data{};
    [[nodiscard]] explicit operator bool() const { return count && data; }
};

struct runtime
{
    std::uintptr_t engine{};
    std::uintptr_t ui_panel_vtable{};
    std::uintptr_t button_vtable{};
    std::uintptr_t class_symbol_table{};
    std::uint32_t registry_offset{};
    bool attempted{};
    panel_class_storage class_storage{};
};

struct geometry
{
    float x{};
    float y{};
    float width{};
    float height{};
    float root_width{};
    float root_height{};
};

using geometry_failure = std::uint32_t;

class resolver
{
public:
    const runtime& get();

private:
    runtime m_runtime{};
    std::chrono::steady_clock::time_point m_next_retry{};
    std::uint32_t m_reported_stages{0xffffffffu};
};

[[nodiscard]] HWND active_root_window();
[[nodiscard]] std::uint32_t decode_registry_offset(const platform::windows::process_session& process,
                                                   std::uintptr_t method);
[[nodiscard]] std::uintptr_t decode_engine_member(const platform::windows::process_session& process,
                                                  std::uintptr_t object, std::uintptr_t method);
[[nodiscard]] bool panel_has_class(std::uintptr_t panel, const runtime& runtime, std::string_view expected);
[[nodiscard]] bool panel_has_class_strict(std::uintptr_t panel, const runtime& runtime, std::string_view expected);
[[nodiscard]] bool panel_flag_visible(std::uintptr_t panel);
[[nodiscard]] std::expected<geometry, geometry_failure> inspect_geometry(const runtime& runtime, std::uintptr_t panel);
[[nodiscard]] std::expected<POINT, geometry_failure> screen_point(const runtime& runtime, std::uintptr_t panel,
                                                                  HWND window, float x_fraction = 0.5f,
                                                                  float y_fraction = 0.5f);
[[nodiscard]] std::string panel_id(std::uintptr_t panel);
[[nodiscard]] bool is_panel(const runtime& runtime, std::uintptr_t panel);
[[nodiscard]] bool has_ancestor(std::uintptr_t panel, std::string_view id, int depth = 40);

class catalog
{
public:
    explicit catalog(std::vector<std::string> ids, std::uint32_t chunk = 2048);
    bool step(const runtime& runtime);
    [[nodiscard]] std::vector<std::uintptr_t> panels(const runtime& runtime, std::string_view id) const;
    [[nodiscard]] std::uintptr_t visible(const runtime& runtime, std::string_view id,
                                         std::string_view ancestor = {}) const;
    [[nodiscard]] bool pass_completed() const noexcept { return m_passes > 0; }
    void reset();

private:
    std::vector<std::string> m_ids{};
    std::uint32_t m_chunk{};
    std::uint32_t m_cursor{};
    std::uint64_t m_passes{};
    std::unordered_map<std::string, std::vector<std::uintptr_t>> m_found{};
    std::unordered_map<std::string, std::vector<std::uintptr_t>> m_building{};
    std::vector<std::uintptr_t> m_slot_panel{};
    std::vector<std::uint32_t> m_slot_generation{};
    std::vector<std::int16_t> m_slot_match{};
};
}
