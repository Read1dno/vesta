#pragma once

#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>

namespace scripting::sandbox::detail
{
inline constexpr std::size_t max_script_bytes = 8u << 20;

[[nodiscard]] inline std::optional<std::string> read_script_snapshot(const std::filesystem::path& file)
{
    std::ifstream input(file, std::ios::binary | std::ios::ate);
    const auto end = input.tellg();
    if (end <= 0 || static_cast<std::uintmax_t>(end) > max_script_bytes)
        return std::nullopt;
    std::string source(static_cast<std::size_t>(end), '\0');
    input.seekg(0);
    if (!input.read(source.data(), static_cast<std::streamsize>(source.size())) ||
        input.peek() != std::char_traits<char>::eof() || input.bad())
        return std::nullopt;
    return source;
}

[[nodiscard]] inline std::string_view lua_text_chunk(std::string_view source) noexcept
{
    if (source.starts_with("\xEF\xBB\xBF"))
        source.remove_prefix(3);
    if (source.starts_with('#'))
    {
        const auto newline = source.find('\n');
        if (newline == std::string_view::npos)
            return {};
        source.remove_prefix(newline);
    }
    return source;
}
}
