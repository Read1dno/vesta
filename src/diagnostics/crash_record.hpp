#pragma once
#include <filesystem>

namespace diagnostics
{
[[nodiscard]] bool take_previous_crash(const std::filesystem::path& directory = {}) noexcept;

[[nodiscard]] bool install_crash_recorder(const std::filesystem::path& directory = {}) noexcept;
}
