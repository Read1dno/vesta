#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

namespace config::file
{

inline constexpr int k_format = 2;
inline constexpr std::size_t k_max_bytes = 1u << 20;
inline constexpr std::size_t k_max_name_bytes = 48;

enum class problem : std::uint8_t
{
    none,
    unreadable,
    too_large,
    not_json,
    too_complex,
    not_a_config,
    newer_format,
    bad_name,
    bad_settings,
};

[[nodiscard]] const char* describe(problem value) noexcept;

struct document
{
    std::string name{};
    std::int64_t saved_at{};
    nlohmann::json settings = nlohmann::json::object();
    bool legacy{};
};

[[nodiscard]] std::expected<document, problem> parse(std::string_view bytes, bool accept_legacy);
[[nodiscard]] std::expected<document, problem> read(const std::filesystem::path& path, bool accept_legacy);

[[nodiscard]] std::string serialize(std::string_view name, const nlohmann::json& settings, std::int64_t saved_at);

[[nodiscard]] std::string clean_name(std::string_view name);
[[nodiscard]] bool valid_name(std::string_view name);

[[nodiscard]] std::wstring file_stem_for(std::string_view name);
}
