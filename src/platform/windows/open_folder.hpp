#pragma once
#include <filesystem>
#include <string>

namespace platform::windows
{
[[nodiscard]] std::wstring explorer_command_line(const std::wstring& windows_directory,
                                                 const std::filesystem::path& folder);

[[nodiscard]] bool open_folder(const std::filesystem::path& folder) noexcept;
}
