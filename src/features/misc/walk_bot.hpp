#pragma once

#include <features/misc/input_lifecycle.hpp>
#include <features/misc/walk_bot_logic.hpp>

#include <unordered_set>
#include <diagnostics/rate_gate.hpp>
#include <foundation/math/vector.hpp>
#include <render/draw.hpp>
#include <simulation/nav_mesh.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace features::misc
{
class walk_bot_t
{
public:
    void tick();
    void on_render(render::draw::draw_list& draw_list);

private:
    using owned_control = input_lifecycle::owned_control;
    using step = simulation::nav_graph::step;
    using move = simulation::nav_graph::move;
    using clock = std::chrono::steady_clock;

    enum class action : std::uint8_t
    {
        none,
        jump,
        crouch_jump,
        ladder_up,
        ladder_down,
    };

    struct path_point
    {
        foundation::vec3 position{};
        float distance{};
        action act{action::none};
        foundation::vec3 goal{};
        float goal_distance{};
        std::int32_t ladder{-1};
        std::uint32_t from{};
        std::uint32_t to{};
        bool duck{};
        bool in_action{};
    };
    using path = std::vector<path_point>;

    struct player_state
    {
        std::uintptr_t pawn{};
        std::uintptr_t controller{};
        foundation::vec3 origin{};
        foundation::vec3 velocity{};
        foundation::vec3 view{};
        foundation::vec3 eye{};
        int team{};
        bool spatial_ready{}, view_ready{};
        bool on_ground{};
        bool on_ladder{};
        bool in_buy_zone{};
        bool buy_menu_open{}, cursor_captured{};
        bool immune{};
        bool moved{};
        bool has_main_weapon{}, has_dm_selection{}, active_pistol{};
        float spawn_time{};
        int money{-1};
    };

    struct obstacle
    {
        enum class kind : std::uint8_t
        {
            none,
            door,
            breakable,
        };
        kind type{kind::none};
        std::uintptr_t entity{};
        foundation::vec3 center{};
        float distance{};
    };

    struct gaze
    {
        enum class mode : std::uint8_t
        {
            route,
            fixed_pitch,
            aim,
            fight,
        };
        mode how{mode::route};
        foundation::vec3 point{};
        float pitch{};
        float urgency{};
    };

    [[nodiscard]] bool read_player(player_state& out) const;
    struct combat_plan
    {
        enum class kind : std::uint8_t
        {
            none,
            engage,
            react,
        };
        kind what{kind::none};
        gaze view{};
    };
    [[nodiscard]] combat_plan combat(const player_state& player, clock::time_point now);
    [[nodiscard]] gaze frame_corridor(const path& route, const player_state& player, const gaze& along,
                                     clock::time_point now);
    [[nodiscard]] bool game_ui_open(const player_state& player) const;
    [[nodiscard]] static bool same_level(const player_state& player, const foundation::vec3& point);

    [[nodiscard]] std::shared_ptr<const path>
    build_path(const simulation::nav_graph& graph, const std::vector<step>& steps, const foundation::vec3& start) const;
    [[nodiscard]] bool plan_to(const simulation::nav_graph& graph, const player_state& player, std::uint32_t goal_area,
                               const foundation::vec3& goal_point, bool require_direct);
    [[nodiscard]] bool plan_random(const simulation::nav_graph& graph, const player_state& player);
    [[nodiscard]] bool plan_hunt(const simulation::nav_graph& graph, const player_state& player, clock::time_point now);
    [[nodiscard]] bool plan_recording(const simulation::nav_graph& graph, const player_state& player);
    void install_path(std::shared_ptr<const path> route, const foundation::vec3& destination);
    void reset_route();

    [[nodiscard]] gaze drive(const simulation::nav_graph& graph, const path& route, const player_state& player,
                             clock::time_point now);
    [[nodiscard]] foundation::vec3 clear_steering(const path& route, const player_state& player, float progress,
                                                  float cap) const;
    void watch_progress(const simulation::nav_graph& graph, const path& route, const player_state& player,
                        clock::time_point now, bool pressing);
    void scan_obstacles(const path& route, const player_state& player, clock::time_point now);
    void press_towards(const foundation::vec3& direction, float view_yaw, bool allow_backstep = false);
    [[nodiscard]] bool set_control(owned_control& control, bool pressed);
    void bind_controls();
    void gate_movement(bool enabled);
    void release_keys();
    void stop_walking();
    void tap_key(std::uint16_t key);
    void vary_route();
    void arm_dm_buy(clock::time_point now, bool after_match_reset);
    [[nodiscard]] bool dm_auto_buy(const player_state& player, clock::time_point now, bool focused);
    void cancel_dm_buy();
    void release_tapped_key(bool now_anyway);
    void tap_attack(clock::time_point now);

    void look(const player_state& player, const gaze& target, bool blocked, clock::time_point now);

    void auto_buy(const player_state& player, clock::time_point now);
    void auto_reload(const player_state& player, const path* route, clock::time_point now);
    void record(const player_state& player, clock::time_point now);
    void load_recordings(const std::string& map, int team);
    void note_idle(std::uint32_t reason);

    mutable std::mutex m_route_mutex{};
    std::shared_ptr<const simulation::nav_graph> m_graph{};
    std::shared_ptr<const path> m_path{};
    std::atomic<float> m_progress{};
    foundation::vec3 m_destination{};
    foundation::vec3 m_last_origin{};
    bool m_has_destination{};
    bool m_walking{};
    bool m_recording_active{};

    owned_control m_forward{}, m_back{}, m_left{}, m_right{}, m_duck{}, m_jump{};
    std::vector<std::uint16_t> m_gated_keys{};
    std::array<clock::time_point, 4> m_axis_changed{};
    foundation::vec3 m_steer_dir{};
    clock::time_point m_steer_at{};
    bool m_steer_valid{};
    bool m_turning_to_route{};
    clock::time_point m_player_until{};

    std::size_t m_action_index{static_cast<std::size_t>(-1)};
    clock::time_point m_action_started{};
    clock::time_point m_jump_pressed{};
    int m_jump_attempts{};
    bool m_left_ground{};
    std::set<std::pair<std::uint32_t, std::uint32_t>> m_banned{};

    clock::time_point m_off_path_since{};
    clock::time_point m_stuck_since{};
    int m_stuck_stage{};
    int m_replans_here{};
    foundation::vec3 m_stuck_at{};
    clock::time_point m_stuck_jump_until{};

    std::uintptr_t m_pawn{};
    bool m_was_alive{};
    foundation::vec3 m_previous_origin{};
    bool m_previous_origin_valid{};
    foundation::vec3 m_heading{};
    std::deque<foundation::vec3> m_recent{};
    std::uintptr_t m_hunt_target{};
    foundation::vec3 m_hunt_planned_at{};
    clock::time_point m_next_hunt_plan{};
    clock::time_point m_next_plan{};
    std::uint32_t m_idle_reason{0xffffffffu};
    diagnostics::rate_gate m_idle_note{std::chrono::seconds(3)};
    diagnostics::rate_gate m_buy_note{std::chrono::seconds(5)};
    std::mt19937 m_random{std::random_device{}()};

    obstacle m_obstacle{};
    std::uintptr_t m_noted_obstacle{};
    std::unordered_map<std::uintptr_t, clock::time_point> m_used_doors{};

    std::atomic<foundation::vec3> m_render_obstacle{};
    clock::time_point m_next_obstacle_scan{};
    clock::time_point m_next_use{};
    clock::time_point m_next_attack{};
    clock::time_point m_attack_release{};
    bool m_attack_down{};

    foundation::vec3 m_view_observed{};
    bool m_view_observed_valid{};
    foundation::vec2 m_view_pending{};
    foundation::vec2 m_view_velocity{};
    walk_logic::navigation_goal m_nav_goal{};
    walk_logic::navigation_axis m_nav_pitch{};
    walk_logic::navigation_axis m_nav_yaw{};
    walk_logic::view_window m_nav_pitch_window{};
    walk_logic::view_window m_nav_yaw_window{};
    bool m_turn_active{};
    float m_turn_progress{};
    float m_turn_duration{};
    float m_turn_curve{};
    foundation::vec2 m_turn_goal{};
    foundation::vec3 m_turn_point{};
    foundation::vec2 m_mouse_remainder{};
    clock::time_point m_view_resume_at{};
    clock::time_point m_view_ramp_from{};
    clock::time_point m_view_last_step{};
    std::chrono::milliseconds m_view_pause{};
    bool m_view_holding{};
    std::uintptr_t m_view_target{};
    float m_noise_phase{};

    std::int32_t m_last_health{};
    clock::time_point m_hit_at{};
    std::uintptr_t m_fight_target{};
    clock::time_point m_fight_seen_at{};
    clock::time_point m_react_until{};
    foundation::vec3 m_react_point{};

    std::vector<std::uint16_t> m_buy_queue{};
    std::vector<walk_logic::buy_entry> m_buy_selected{};
    std::vector<buy_logic::slot> m_buy_loadout{};
    std::size_t m_buy_keys_sent{};
    clock::time_point m_next_buy_key{};
    bool m_buy_waiting_menu{};
    clock::time_point m_buy_first_key{};
    clock::time_point m_buy_started_at{};
    int m_buy_team{};
    std::uint64_t m_buy_attempt_life{};
    int m_buy_attempt_round{-1};
    unsigned m_buy_open_attempts{};
    walk_logic::headway m_headway{};
    clock::time_point m_runup_until{};
    int m_runups{};
    std::unordered_set<std::uint32_t> m_unreachable{};
    walk_logic::corridor_view m_corridor_view{};
    float m_ladder_peak_z{};
    clock::time_point m_ladder_exit_since{};
    clock::time_point m_ladder_rising_at{};
    std::uint32_t m_route_seed{};
    float m_route_lane{};
    float m_route_corner_margin{10.0f};
    std::uint16_t m_tapped_key{};
    clock::time_point m_tapped_release{};
    std::uint64_t m_life{};
    walk_logic::dm_buy_phase m_dm_phase{walk_logic::dm_buy_phase::done};
    clock::time_point m_dm_phase_at{}, m_dm_armed_at{};
    std::uint64_t m_dm_request{}, m_dm_epoch{};
    walk_logic::dm_reset_watch m_dm_reset_watch{};
    bool m_dm_after_match_reset{};
    std::uint16_t m_dm_definition{}, m_dm_menu_key{};
    bool m_dm_reported_confirmation{};
    std::uint64_t m_bought_life_round{};
    int m_bought_round{-1};
    clock::time_point m_spawned_at{};
    float m_spawn_time{};
    clock::time_point m_next_reload_check{};
    clock::time_point m_reload_cooldown{};

    walk_logic::recording m_recording{};
    bool m_record_key_was_down{};
    std::string m_recordings_map{};
    int m_recordings_team{};
    std::vector<walk_logic::recording> m_recordings{};
    std::shared_ptr<const std::vector<walk_logic::recording>> m_recordings_shown{};

    std::vector<std::uint8_t> m_edge_visible{};
    std::size_t m_edge_cursor{};
    const void* m_edge_graph{};
};

walk_bot_t& walk_bot();
}
