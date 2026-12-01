#pragma once

#include <mutex>
#include <string>

#include <nlohmann/json.hpp>

namespace config
{

struct configuration_store
{
    bool write_cache() const;
    bool read_cache();
    [[nodiscard]] std::string cache_path() const;

private:
    mutable std::mutex m_cache_mutex{};
    mutable std::string m_last_written{};
};

}
