#pragma once

#include <platform/windows/data_paths.hpp>

#include <filesystem>
#include <string_view>
#include <system_error>

namespace platform::windows::runtime_storage
{

[[nodiscard]] data_storage::migration_result initialize();
[[nodiscard]] data_storage::migration_result initialize(data_storage::resolved_locations locations);
[[nodiscard]] const data_storage::locations& paths() noexcept;

}

namespace platform::windows
{
enum class parent_directory { create_if_missing, existing_only };
[[nodiscard]] std::error_code write_file_atomically(
    const std::filesystem::path& target, std::string_view contents,
    parent_directory parent = parent_directory::create_if_missing) noexcept;
}
