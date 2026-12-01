#pragma once

#include <filesystem>
#include <optional>
#include <string>

struct lua_State;

namespace scripting::sandbox
{
[[nodiscard]] std::optional<std::string> verified_script_source(const std::filesystem::path& file);

[[nodiscard]] bool trusted(const std::filesystem::path& file);

void open_restricted(lua_State* state, const std::filesystem::path& script_folder,
                     const std::filesystem::path& modules_folder);
}
