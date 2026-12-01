#pragma once

#include <windows.h>

#include <cstdint>
#include <array>

#include <foundation/color.hpp>
#include <config/game_controls.hpp>

namespace config
{

struct general_profile
{
    enum class screen_anchor : std::uint8_t
    {
        top_left,
        top_right,
        bottom_left,
        bottom_right
    };

    struct screen_layout
    {
        constexpr screen_layout(const float x = 40.0f, const float y = 40.0f)
            : offset_x(x)
            , offset_y(y)
            , legacy_position_x(x)
            , legacy_position_y(y)
        {
        }

        screen_anchor anchor{screen_anchor::top_left};
        float offset_x{40.0f};
        float offset_y{40.0f};
        float scale{1.0f};
        int version{1};

        float legacy_position_x{40.0f};
        float legacy_position_y{40.0f};
    };

    struct bullet_tracers
    {
        bool enabled{false};
        foundation::rgba color{192, 203, 229, 200};
        float duration{2.0f};
        float thickness{1.5f};
        bool bloom{true};
        int max_count{40};
        bool draw_cubes{true};
        bool draw_line{true};
        float cube_half{1.25f};
        foundation::rgba cube_edge_color{192, 203, 229, 230};
        float cube_face_alpha{38.0f};
        float fade_near{45.0f};
        float fade_far{160.0f};
    } m_bullet_tracers{};

    struct hitmarker
    {
        bool enabled{true};
        foundation::rgba color{245, 247, 250, 255};
        float size{8.0f};
        float gap{3.0f};
        float thickness{1.5f};
        float duration{0.55f};
    } m_hitmarker{};

    struct hitsound
    {
        bool enabled{true};
        int style{4};
        float volume{0.55f};
        bool show_damage{true};
        foundation::rgba damage_color{255, 108, 112, 255};
        float damage_size{13.0f};
        float damage_duration{0.75f};
        float damage_rise{30.0f};
    } m_hitsound{};

    struct grenades
    {
        bool enabled{true};
        bool local_only{false};
        foundation::rgba color{255, 255, 255, 200};
        float thickness{2.0f};
        bool bloom{true};
        foundation::rgba bloom_color{120, 170, 255, 58};
        float bloom_radius{3.0f};
        bool show_bounces{true};
        foundation::rgba bounce_color{120, 170, 255, 235};
        float bounce_size{4.0f};
        bool show_endpoint{true};
        foundation::rgba endpoint_color{255, 255, 255, 235};
        float endpoint_size{8.0f};
    } m_grenades{};

    struct nade_helper
    {
        bool enabled{false};

        float draw_distance{800.0f};
        float stand_distance{220.0f};
        float stand_radius{22.0f};
        float release_radius{6.0f};
        float height_tolerance{8.0f};

        bool show_action{true};
        bool show_distance{true};

        foundation::rgba plaque_background{12, 13, 18, 205};
        foundation::rgba plaque_text{245, 245, 250, 255};
        foundation::rgba plaque_accent{120, 170, 255, 255};
        foundation::rgba stand_marker{120, 170, 255, 235};
        foundation::rgba stand_marker_active{110, 235, 140, 245};
        foundation::rgba aim_marker{245, 245, 250, 235};

        bool aim_assist{true};
        bool auto_release{true};
        int aim_key{VK_XBUTTON2};
        int aim_smoothing{18};
        float aim_threshold{0.35f};
        int lock_time_ms{45};
    } m_nade_helper{};

    struct watermark
    {
        bool enabled{true};
        screen_layout layout{40.0f, 40.0f};
        bool vertical{};
        bool show_ping{true};
        bool show_loss{true};
        bool show_cpu{true};
        bool show_fps{true};
    } m_watermark{};

    struct spectator_list
    {
        bool enabled{false};
        bool show_avatars{true};
        screen_layout layout{40.0f, 320.0f};
    } m_spectator_list{};

    struct event_log
    {
        bool enabled{false};
        screen_layout layout{40.0f, 410.0f};
        float duration{5.0f};
        int max_entries{5};
        bool show_shots{true};
        bool show_hits{true};
        bool show_kills{true};
        bool show_misses{true};
        bool show_blocked{true};
        bool show_info{true};
    } m_event_log{};

    struct keybind_list
    {
        bool enabled{false};
        screen_layout layout{40.0f, 260.0f};
        bool show_always{true};
        bool show_hold{true};
        bool show_toggle{true};
    } m_keybind_list{};

    struct bomb_info
    {
        screen_layout layout{40.0f, 200.0f};
    } m_bomb_info{};

    struct bunny_hop
    {
        bool enabled{false};
        int activation_key{VK_SPACE};
    } m_bunny_hop{};

    struct edge_jump
    {
        bool enabled{false};
        int activation_key{VK_XBUTTON1};
    } m_edge_jump{};

    struct walk_bot
    {
        enum mode_t : int
        {
            random_points = 0,
            recorded = 1,
            mode_count
        };
        bool enabled{false};
        int mode{random_points};
        bool hunt{false};
        bool look{true};
        bool breakables{true};
        int record_key{VK_F8};
        bool show_recordings{false};
        bool aim{true};
        float aim_speed{1.0f};
        bool autofire{true};
        bool react_to_hits{true};
        bool show_path{true};
        foundation::rgba path_color{120, 170, 255, 220};
        float path_thickness{2.0f};
        bool show_mesh{true};
        foundation::rgba mesh_color{235, 240, 255, 46};
        float mesh_distance{1400.0f};

        bool auto_buy{false};
        static constexpr int k_buy_weapon_count = 36;
        struct buy_item
        {
            bool enabled{};
            std::array<char, 4> code{};
            int side{};
            int money_rule{};
            int money{2000};
            int weapon{};
        };
        static constexpr int k_buy_items = 10;
        struct buy_preset
        {
            bool custom{};
            bool random_one{};
            int count{};
            std::array<buy_item, k_buy_items> items{};
        };
        enum buy_mode : int
        {
            buy_default,
            buy_premier,
            buy_competitive,
            buy_wingman,
            buy_casual,
            buy_deathmatch,
            buy_mode_count
        };
        std::array<buy_preset, buy_mode_count> buy_presets{};
        int buy_edit{};
        int buy_side_edit{};
        bool auto_reload{true};

        bool auto_rejoin{false};
        int game_mode{0};
        int team{0};
        bool auto_disconnect{false};
        int disconnect_score{450};
        int disconnect_minutes{4};
        int disconnect_spread{20};
    } m_walk_bot{};

    game_controls m_game_controls{};

    struct auto_stop
    {
        bool enabled{false};
        bool physical_fire{true};
        bool predictive_trigger{true};
        float stop_speed{8.0f};
        float required_shoot_speed{34.0f};
    } m_auto_stop{};

    static constexpr int k_language_count = 2;
    int language{0};
    float menu_scale{1.0f};
    struct interface_palette
    {
        foundation::rgba background{13, 13, 18, 217};
        foundation::rgba panel{20, 20, 26, 179};
        foundation::rgba card{28, 28, 36, 153};
        foundation::rgba popup{13, 13, 18, 199};
        foundation::rgba accent{124, 58, 237, 255};
        foundation::rgba text{248, 248, 242, 255};
        foundation::rgba muted_text{161, 161, 170, 255};
        foundation::rgba border{255, 255, 255, 15};
        foundation::rgba hover{255, 255, 255, 20};
    } palette{};

    bool auto_accept{true};
    bool obs_bypass{false};
    bool limit_fps{true};
    int fps_limit{240};
    bool use_gpu{true};
    int cpu_priority{1};
    int gpu_priority{0};
};

}
