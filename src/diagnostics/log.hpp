#pragma once

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace diagnostics
{

class logger
{
public:
    [[nodiscard]] bool open(std::string_view title);

    template<typename... args_t>
    void info(std::format_string<args_t...> pattern, args_t&&... args) const
    {
        print(message_level::information, pattern, std::forward<args_t>(args)...);
    }

    template<typename... args_t>
    void success(std::format_string<args_t...> pattern, args_t&&... args) const
    {
        print(message_level::success, pattern, std::forward<args_t>(args)...);
    }

    template<typename... args_t>
    void warning(std::format_string<args_t...> pattern, args_t&&... args) const
    {
        record(message_level::warning, pattern.get());
        print(message_level::warning, pattern, std::forward<args_t>(args)...);
    }

    [[nodiscard]] static std::uint32_t message_code(std::string_view pattern) noexcept;

private:
    enum class message_level : std::uint8_t
    {
        information,
        warning,
        success,
    };

    template<typename... args_t>
    void print([[maybe_unused]] message_level level, [[maybe_unused]] std::format_string<args_t...> pattern,
               [[maybe_unused]] args_t&&... args) const
    {
#if defined(VESTA_ENABLE_CONSOLE) && VESTA_ENABLE_CONSOLE
        write(level, message_code(pattern.get()), std::format(pattern, std::forward<args_t>(args)...));
#endif
    }

    static void record(message_level level, std::string_view pattern) noexcept;
    void write(message_level level, std::uint32_t code, std::string_view message) const;

    void* m_output{};
};

[[nodiscard]] const logger& process_log() noexcept;

[[nodiscard]] std::string current_exception_message() noexcept;

}
