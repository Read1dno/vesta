#pragma once

#include <features/misc/match_flow_logic.hpp>
#include <features/misc/ui_session.hpp>
#include <game/panorama/panorama.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <random>

namespace features::misc
{
struct game_rules_state
{
    bool valid{};
    bool freeze{};
    bool warmup{}, warmup_known{};
    float round_start{};
    bool round_start_known{};
    bool match_ended{};
    int phase{};
    int rounds{};
};
[[nodiscard]] game_rules_state read_game_rules();

class match_flow_t
{
public:
    match_flow_t();
    ~match_flow_t();
    match_flow_t(const match_flow_t&) = delete;
    match_flow_t& operator=(const match_flow_t&) = delete;

    void tick();
    void request_spawn_purchase(std::uint64_t token) noexcept { m_spawn_buy.store(token, std::memory_order_release); }
    [[nodiscard]] bool spawn_purchase_clicked(std::uint64_t token) const noexcept
    {
        return token && m_spawn_buy_clicked.load(std::memory_order_acquire) == token;
    }
    [[nodiscard]] ui_session::screen observed_screen() const noexcept
    {
        const auto time = m_screen_at.load(std::memory_order_acquire);
        if (!match_logic::input_hold_fresh(clock::time_point{clock::duration{time}}, clock::now()))
            return ui_session::screen::unknown;
        return m_screen.load(std::memory_order_relaxed);
    }
    [[nodiscard]] bool buy_panel_open() const noexcept
    {
        return match_logic::input_hold_fresh(clock::time_point{clock::duration{
            m_buy_open_at.load(std::memory_order_acquire)}}, clock::now());
    }

    [[nodiscard]] bool holds_input() const noexcept
    {
        return match_logic::input_hold_fresh(clock::time_point{clock::duration{
            m_holds_input.load(std::memory_order_acquire)}}, clock::now());
    }

private:
    using clock = std::chrono::steady_clock;
    using action = match_logic::action;

    struct click
    {
        enum class phase : std::uint8_t
        {
            idle,
            moved,
            pressed,
        };
        phase step{phase::idle};
        POINT saved{};
        bool saved_valid{};
        std::uintptr_t panel{}, popup{};
        std::uint64_t spawn_buy{};
        HWND window{};
        POINT target{};
        float fx{}, fy{};
        std::string id{};
        action pending{action::none};
        clock::time_point started{};
    };

    [[nodiscard]] match_logic::observation observe(const game::panorama::runtime& runtime, clock::time_point now,
                                                   ui_session::screen native);
    [[nodiscard]] bool perform(action next, const match_logic::observation& seen, const match_logic::settings& rules,
                               const game::panorama::runtime& runtime, HWND window);
    [[nodiscard]] std::uintptr_t visible_buy_button(const game::panorama::runtime& runtime,
                                                      std::uint16_t definition = 0) const;
    [[nodiscard]] bool start_click(const game::panorama::runtime& runtime, std::uintptr_t panel, HWND window);
    void advance_click(bool allow_press = true);
    void cancel_unpressed_click();
    void publish_input_hold(bool held);
    void tap_escape();
    [[nodiscard]] bool tap_team_key(std::uint16_t key);
    [[nodiscard]] std::uintptr_t top_popup(const game::panorama::runtime& runtime, bool in_game);
    void publish_screen(ui_session::screen value, clock::time_point now);
    bool m_click_in_game{};
    void release_escape(bool now_anyway);
    void release_team_key(bool now_anyway);

    std::unique_ptr<game::panorama::resolver> m_resolver;
    game::panorama::catalog m_catalog;
    match_logic::memory m_memory{};
    match_logic::lobby_attempts m_lobby_attempts{};
    click m_click{};
    clock::time_point m_next_action{};
    clock::time_point m_next_observe{}, m_next_catalog{};
    clock::time_point m_joined_at{};
    clock::time_point m_last_action{};
    float m_seconds_limit{};
    bool m_in_game{}, m_was_rejoining{};
    std::atomic<ui_session::screen> m_screen{ui_session::screen::unknown};
    std::atomic<std::int64_t> m_screen_at{};
    std::atomic<std::int64_t> m_holds_input{};
    std::atomic<std::int64_t> m_buy_open_at{};
    std::atomic<std::uint64_t> m_spawn_buy{}, m_spawn_buy_clicked{};
    std::uintptr_t m_play_target{}, m_official_target{}, m_mode_target{}, m_start_target{}, m_switch_target{};
    std::uintptr_t m_popup_close{};
    std::uintptr_t m_popup_accept{}, m_top_popup{}, m_reported_modal{};
    bool m_escape_held{};
    clock::time_point m_escape_release{};
    std::uint16_t m_team_key{};
    clock::time_point m_team_key_release{};
    std::mt19937 m_random{std::random_device{}()};
};

match_flow_t& match_flow();
}
