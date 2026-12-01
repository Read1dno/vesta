#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace assets::kv3
{

class object;

using array = std::vector<object>;
using dict = std::map<std::string, object>;

class object
{
public:
    using value_t = std::variant<std::monostate,
                                 bool, std::int64_t, std::uint64_t, double, std::string,
                                 std::vector<std::uint8_t>,
                                 array, dict>;

    object() = default;
    object(value_t v)
        : m_value(std::move(v))
    {
    }

    [[nodiscard]] bool is_dict() const { return std::holds_alternative<dict>(m_value); }
    [[nodiscard]] bool is_array() const { return std::holds_alternative<array>(m_value); }
    [[nodiscard]] bool is_null() const { return std::holds_alternative<std::monostate>(m_value); }

    [[nodiscard]] const object* find(const std::string& key) const;
    [[nodiscard]] const object* at(std::size_t index) const;
    [[nodiscard]] const object& get(const std::string& key) const;
    [[nodiscard]] const object& get(std::size_t index) const;
    [[nodiscard]] std::size_t size() const;

    [[nodiscard]] std::string as_string() const;
    [[nodiscard]] double as_double() const;
    [[nodiscard]] std::int64_t as_int() const;
    [[nodiscard]] bool as_bool() const;

    [[nodiscard]] bool as_float3(float out[3]) const;
    [[nodiscard]] bool as_float4(float out[4]) const;

    value_t m_value{};
};

struct document
{
    std::array<std::uint8_t, 16> format_guid{};
    object root{};
};

enum class failure : std::uint8_t
{
    truncated = 1,
    not_kv3,
    unsupported_version,
    unknown_compression,
    invalid_header,
    section_out_of_range,
    string_table,
    decompression,
    missing_trailer,
    unknown_node_type,
    blob_table,
};

class decode_error : public std::runtime_error
{
public:
    decode_error(const failure reason, const std::string& message)
        : std::runtime_error(message)
        , m_reason(reason)
    {
    }

    [[nodiscard]] failure reason() const noexcept { return m_reason; }
    void describe_block(const int version, const std::uint32_t compression) noexcept
    {
        m_version = static_cast<std::uint8_t>(version);
        m_compression = static_cast<std::uint8_t>(compression);
    }
    [[nodiscard]] std::uint32_t code() const noexcept
    {
        return static_cast<std::uint32_t>(m_reason) | static_cast<std::uint32_t>(m_version) << 8 |
               static_cast<std::uint32_t>(m_compression == 0xFF ? 0 : m_compression + 1) << 16;
    }

private:
    failure m_reason{};
    std::uint8_t m_version{};
    std::uint8_t m_compression{0xFF};
};

[[nodiscard]] document decode(const std::uint8_t* data, std::size_t size);

inline document decode(const std::vector<std::uint8_t>& data)
{
    return decode(data.data(), data.size());
}

}
