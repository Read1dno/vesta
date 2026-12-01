#pragma once
#include <filesystem>

namespace diagnostics
{
[[nodiscard]] std::filesystem::path default_logs_directory();
}
