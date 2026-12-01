#pragma once

#include <config/config_file.hpp>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace config
{
struct library_entry
{
    std::filesystem::path path{};
    std::string name{};
    std::int64_t saved_at{};
    file::problem problem{};
    bool legacy{};
};

class config_library
{
public:
    enum class outcome : std::uint8_t
    {
        done,
        no_folder,
        folder_unusable,
        invalid_name,
        name_taken,
        rejected,
        missing,
        write_failed,
        delete_failed,
    };

    [[nodiscard]] static const char* describe(outcome value) noexcept;

    [[nodiscard]] const std::optional<std::filesystem::path>& folder();
    outcome set_folder(const std::filesystem::path& folder);

    void refresh(bool force = false);
    [[nodiscard]] bool folder_available() const noexcept { return m_folder_available; }
    [[nodiscard]] const std::vector<library_entry>& entries() const noexcept { return m_entries; }

    outcome load(const library_entry& entry);
    outcome save_current_as(std::string_view name);
    outcome overwrite(library_entry entry);
    outcome rename(library_entry entry, std::string_view name);
    outcome duplicate(library_entry entry);
    outcome remove(const library_entry& entry);
    outcome import_file(const std::filesystem::path& source);

    [[nodiscard]] bool is_active(const library_entry& entry) const;
    [[nodiscard]] file::problem last_problem() const noexcept { return m_last_problem; }

    struct notice
    {
        outcome result{outcome::done};
        file::problem problem{};
        const char* success{""};
        std::chrono::steady_clock::time_point at{};
    };
    void note(const outcome result, const char* success = "")
    {
        m_notice = {result, m_last_problem, success, std::chrono::steady_clock::now()};
    }
    [[nodiscard]] const notice& last_notice() const noexcept { return m_notice; }

private:
    struct cached_file
    {
        std::filesystem::file_time_type written{};
        std::uintmax_t size{};
        library_entry entry{};
    };

    [[nodiscard]] bool name_taken(std::string_view name, const std::filesystem::path& except = {}) const;
    [[nodiscard]] std::filesystem::path free_path_for(std::string_view name) const;
    [[nodiscard]] std::string unique_name(std::string_view base) const;
    outcome write(const std::filesystem::path& path, std::string_view name, const nlohmann::json& settings);

    [[nodiscard]] outcome ready_for_write();
    bool m_folder_read{};
    bool m_folder_available{};
    std::optional<std::filesystem::path> m_folder{};
    std::vector<library_entry> m_entries{};
    std::unordered_map<std::wstring, cached_file> m_cache{};
    std::chrono::steady_clock::time_point m_next_scan{};
    std::filesystem::path m_active{};
    file::problem m_last_problem{};
    notice m_notice{};
};

[[nodiscard]] config_library& library();
}
