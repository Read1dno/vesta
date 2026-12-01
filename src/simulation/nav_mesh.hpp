#pragma once

#include <foundation/math/vector.hpp>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <stop_token>
#include <string>
#include <vector>

namespace simulation
{
class nav_graph
{
public:
    enum class move : std::uint8_t
    {
        walk,
        jump,
        crouch_jump,
        drop,
        ladder_up,
        ladder_down,
    };

    struct link
    {
        std::uint32_t target{};
        foundation::vec3 portal{};
        foundation::vec3 portal_a{};
        foundation::vec3 portal_b{};
        foundation::vec3 landing{};
        float rise{};
        std::int32_t ladder{-1};
        move kind{move::walk};
        bool low_ceiling{};
    };

    struct area
    {
        std::uint32_t id{};
        std::uint64_t flags{};
        std::vector<foundation::vec3> corners{};
        foundation::vec3 center{};
        foundation::vec3 normal{0.0f, 0.0f, 1.0f};
        foundation::vec3 mins{};
        foundation::vec3 maxs{};
        std::vector<link> links{};
        bool low_ceiling{};
    };

    struct ladder
    {
        std::uint32_t id{};
        float width{};
        foundation::vec3 top{};
        foundation::vec3 bottom{};
        foundation::vec3 facing{};
    };

    struct step
    {
        std::uint32_t from{};
        std::uint32_t to{};
        foundation::vec3 point{};
        foundation::vec3 portal_a{};
        foundation::vec3 portal_b{};
        foundation::vec3 landing{};
        float rise{};
        std::int32_t ladder{-1};
        move kind{move::walk};
        bool low_ceiling{};
    };

    [[nodiscard]] bool parse(const std::vector<std::uint8_t>& data, std::string& error);
    void measure_clearance(std::stop_token stop);

    [[nodiscard]] std::int32_t locate(const foundation::vec3& position, float search_radius = 128.0f) const;
    [[nodiscard]] float floor_height(std::uint32_t area_index, float x, float y) const;
    [[nodiscard]] bool contains_2d(std::uint32_t area_index, float x, float y) const;

    using link_filter = std::function<bool(std::uint32_t from, std::uint32_t to)>;
    using area_weight = std::function<float(std::uint32_t area)>;
    [[nodiscard]] std::vector<step> route(std::uint32_t start, std::uint32_t goal, const foundation::vec3& goal_point,
                                          bool allow_jumps, bool allow_ladders, const link_filter& allowed = {},
                                          const area_weight& weight = {}) const;

    [[nodiscard]] const std::vector<area>& areas() const noexcept { return m_areas; }
    [[nodiscard]] const std::vector<ladder>& ladders() const noexcept { return m_ladders; }
    [[nodiscard]] const std::vector<std::pair<foundation::vec3, foundation::vec3>>& edges() const noexcept
    {
        return m_edges;
    }
    [[nodiscard]] bool empty() const noexcept { return m_areas.empty(); }

private:
    void build_links(const std::vector<std::vector<std::pair<std::uint32_t, std::uint8_t>>>& edge_links,
                     const std::vector<std::vector<std::uint32_t>>& ladder_areas_top,
                     const std::vector<std::vector<std::uint32_t>>& ladder_areas_bottom);

    void build_edges();

    std::vector<area> m_areas{};
    std::vector<ladder> m_ladders{};
    std::vector<std::pair<foundation::vec3, foundation::vec3>> m_edges{};
};

class nav_mesh_holder
{
public:
    [[nodiscard]] std::shared_ptr<const nav_graph> current() const noexcept
    {
        return m_graph.load(std::memory_order_acquire);
    }
    void replace(std::shared_ptr<const nav_graph> graph) noexcept
    {
        m_graph.store(std::move(graph), std::memory_order_release);
    }
    void clear() noexcept { replace(nullptr); }

private:
    std::atomic<std::shared_ptr<const nav_graph>> m_graph{};
};

[[nodiscard]] inline nav_mesh_holder& nav_mesh() noexcept
{
    static nav_mesh_holder value{};
    return value;
}

[[nodiscard]] std::shared_ptr<const nav_graph> load_nav_mesh(const std::string& map, std::stop_token stop);
}
