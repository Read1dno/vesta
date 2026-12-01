#pragma once
#include <cstdint>
#include <diagnostics/log_directory.hpp>
#include <filesystem>
#include <string_view>

namespace diagnostics
{
struct report_result
{
    bool ok{};
    std::uint32_t error{};
    std::filesystem::path path;
};

[[nodiscard]] std::filesystem::path desktop_directory();

[[nodiscard]] report_result export_report(const std::filesystem::path& logs_directory,
                                          const std::filesystem::path& destination_directory,
                                          std::string_view summary) noexcept;

inline constexpr std::string_view report_file_name = "vesta-report.txt";
}
