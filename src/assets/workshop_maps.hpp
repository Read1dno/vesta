#pragma once

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace assets
{
class workshop_map_index
{
public:
    [[nodiscard]] std::string find(const std::vector<std::filesystem::path>& content_roots, std::string_view map_name);

private:
    struct holder
    {
        std::string archive;
        std::filesystem::file_time_type written{};
    };
    void scan(const std::vector<std::filesystem::path>& content_roots);

    std::mutex m_mutex;
    std::unordered_map<std::string, holder> m_maps;
    std::unordered_set<std::string> m_seen;
};
}
