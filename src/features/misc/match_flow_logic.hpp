#pragma once


#include <cstdint>
#include <chrono>

namespace features::misc::match_logic
{
enum class game_mode : int
{
    deathmatch = 0,
    casual,
    competitive,
    wingman,
    premier,
    count
};

[[nodiscard]] constexpr const char* mode_panel_id(const game_mode mode) noexcept
{
    switch (mode)
    {
        case game_mode::casual:
            return "casual";
        case game_mode::competitive:
            return "competitive";
        case game_mode::wingman:
            return "scrimcomp2v2";
        case game_mode::premier:
            return "premier";
        case game_mode::deathmatch:
        default:
            return "deathmatch";
    }
}

[[nodiscard]] constexpr bool mode_needs_accept(const game_mode mode) noexcept
{
    return mode == game_mode::competitive || mode == game_mode::wingman || mode == game_mode::premier;
}

enum class action : std::uint8_t
{
    none,
    dismiss_popup,
    confirm_popup,
    open_play,
    open_matchmaking,
    pick_mode,
    start_search,
    cancel_search,
    accept_match,
    pick_team,
    dismiss_team_menu,
    open_pause_menu = 11,
    exit_to_menu,
    confirm_exit,
    open_team_pause,
    open_team_selector,
    close_team_pause,
};

enum class selection { unknown, selected, clear };
struct observation
{
    bool in_game{};
    bool loading{};
    bool popup{};
    bool dismissible{};
    bool main_menu{};
    bool play_menu{};
    bool manual_play{};
    selection official{};
    selection desired_mode{};
    bool switch_team_visible{};
    bool switch_team_allowed{};
    bool start_visible{};
    bool searching{};
    bool search_stuck{};
    bool accept_visible{};
    bool team_select{};
    int team{};
    bool preferred_team_available{};
    int observed_preference{};
    bool team_join_error{};
    bool assigned_team_available{};
    bool pause_menu{};
    bool match_ended{};
    bool cursor_free{};
    int score{};
    float seconds_on_server{};
};


struct lobby_attempts
{
    action last{action::none};
    std::uintptr_t target{};
    unsigned attempts{};
    constexpr bool allow(action next, std::uintptr_t panel) noexcept
    {
        if (next != last || panel != target) { last = next; target = panel; attempts = 0; }
        return next != action::none && panel != 0 && attempts < 2;
    }
    constexpr void sent() noexcept { ++attempts; }
};

struct settings
{
    bool rejoin{};
    bool disconnect{};
    game_mode mode{game_mode::deathmatch};
    int score_limit{450};
    float seconds_limit{240.0f};
    int team{};
};

struct memory
{
    bool saw_play{};
    bool saw_desired_mode{};
    bool leaving{};
    bool exit_pressed{};
    int wanted_team{};
    bool team_confirmed{};
    bool team_pause_requested{};
    bool team_menu_requested{};
    float team_pause_at{};
    unsigned team_attempts{};
    float retry_team_at{};
    game_mode wanted_mode{game_mode::count};
    bool leave_pause_requested{};
    bool was_in_game{};
};

[[nodiscard]] constexpr bool input_hold_fresh(std::chrono::steady_clock::time_point observed,
                                               std::chrono::steady_clock::time_point now) noexcept
{
    return observed != std::chrono::steady_clock::time_point{} && now >= observed &&
           now - observed < std::chrono::milliseconds(750);
}

[[nodiscard]] constexpr int selection_team(const observation& seen, int preferred) noexcept
{
    if (seen.team == preferred)
        return 0;
    return seen.preferred_team_available && !seen.team_join_error ? preferred : 0;
}

[[nodiscard]] constexpr std::uint16_t selection_key(const int team) noexcept
{

    return team == 2 ? static_cast<std::uint16_t>('1') : team == 3 ? static_cast<std::uint16_t>('2') : 0;
}


[[nodiscard]] constexpr bool team_menu_blocks_input(const observation& seen, const memory&) noexcept
{
    return seen.team_select && !seen.loading;
}

[[nodiscard]] inline action decide(const observation& seen, const settings& rules, memory& state)
{
    if (seen.in_game != state.was_in_game)
    {
        state = {};
        state.was_in_game = seen.in_game;
    }

    if (state.wanted_mode != rules.mode)
    {
        state.wanted_mode = rules.mode;
        state.saw_desired_mode = false;
    }
    if (!seen.in_game && seen.play_menu)
    {
        state.saw_play = true;
        if (seen.official == selection::selected && seen.desired_mode == selection::selected)
            state.saw_desired_mode = true;
    }
    if (seen.loading) return action::none;
    if (seen.popup)
    {
        if (seen.in_game || !rules.rejoin) return action::none;
        if (seen.accept_visible)
            return !seen.manual_play && seen.official == selection::selected &&
                   seen.desired_mode == selection::selected ? action::accept_match : action::none;
        return seen.dismissible ? action::dismiss_popup : action::none;
    }
    if (!seen.in_game && seen.pause_menu) return action::none;

    if (seen.in_game)
    {
        if (seen.match_ended) return action::none;
        const bool changed = state.wanted_team != 0 && state.wanted_team != rules.team;
        if (state.wanted_team != rules.team)
        {
            state.wanted_team = rules.team;
            state.team_confirmed = state.team_pause_requested = state.team_menu_requested = false;
            state.team_attempts = 0;
            state.retry_team_at = changed ? seen.seconds_on_server : 0.0f;
        }
        if (rules.team == seen.team) state.team_confirmed = true;
        if (rules.rejoin && !state.team_confirmed && (rules.team == 2 || rules.team == 3))
        {
            if (seen.team_select)
            {
                if (!selection_team(seen, rules.team) ||
                    state.team_attempts >= 3 || seen.seconds_on_server < state.retry_team_at)
                    return action::none;
                ++state.team_attempts;
                state.retry_team_at = seen.seconds_on_server + 1.0f;
                return action::pick_team;
            }
            if (seen.switch_team_allowed && (seen.team == 2 || seen.team == 3) && !state.team_menu_requested &&
                (seen.seconds_on_server < 25.0f || changed || state.team_pause_requested))
            {
                if (!seen.pause_menu && !seen.cursor_free && !state.team_pause_requested)
                {
                    state.team_pause_requested = true;
                    state.team_pause_at = seen.seconds_on_server;
                    return action::open_team_pause;
                }
                if (seen.pause_menu && state.team_pause_requested)
                {
                    if (seen.switch_team_visible)
                    {
                        state.team_menu_requested = true;
                        return action::open_team_selector;
                    }
                    if (seen.seconds_on_server - state.team_pause_at >= 1.2f)
                    {
                        state.team_menu_requested = true;
                        return action::close_team_pause;
                    }
                }
            }
        }
        if (seen.team_select) return action::none;
        if (!rules.disconnect)
            return action::none;
        if (!state.leaving && seen.score >= rules.score_limit && seen.seconds_on_server >= rules.seconds_limit)
            state.leaving = true;
        if (!state.leaving)
            return action::none;
        if (seen.pause_menu && !state.leave_pause_requested) return action::none;
        if (!seen.pause_menu)
        {
            if (state.leave_pause_requested)
                return action::none;
            state.leave_pause_requested = true;
            return action::open_pause_menu;
        }
        if (state.exit_pressed) return action::none;
        state.exit_pressed = true;
        return action::exit_to_menu;
    }

    if (!rules.rejoin || seen.manual_play || seen.searching)
        return action::none;
    if (!seen.play_menu)
        return seen.main_menu && !state.saw_play ? action::open_play : action::none;
    if (seen.official == selection::unknown)
        return action::none;
    if (seen.official == selection::clear)
        return action::open_matchmaking;
    if (seen.desired_mode == selection::unknown)
        return action::none;
    if (seen.desired_mode == selection::clear)
        return state.saw_desired_mode ? action::none : action::pick_mode;
    return seen.start_visible ? action::start_search : action::none;
}
}
