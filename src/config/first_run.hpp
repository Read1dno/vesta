#pragma once
#include <filesystem>

namespace config::first_run
{

void evaluate(bool profile_existed, const std::filesystem::path& configs);

[[nodiscard]] bool pending() noexcept;

bool complete(const std::filesystem::path& configs);

void repeat(const std::filesystem::path& configs);
}
