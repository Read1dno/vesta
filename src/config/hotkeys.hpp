#pragma once

#include <cstdint>
#include <span>

namespace config
{

struct lifecycle_key_bindings
{
    std::uint16_t menu{};
    std::uint16_t exit{};
};

struct lifecycle_key_choice
{
    std::uint16_t virtual_key{};
    const char* name{};
};

enum class key_change_result : std::uint8_t
{
    saved,
    rejected_invalid,
    rejected_duplicate,
    write_failed
};

[[nodiscard]] lifecycle_key_bindings lifecycle_keys();
[[nodiscard]] bool is_lifecycle_key(std::uint16_t virtual_key);

[[nodiscard]] std::span<const lifecycle_key_choice> lifecycle_key_choices();
[[nodiscard]] const char* lifecycle_key_name(std::uint16_t virtual_key);

[[nodiscard]] key_change_result set_lifecycle_keys(std::uint16_t menu, std::uint16_t exit);

}
