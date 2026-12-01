#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string_view>

namespace features::misc::ui_session
{
enum class screen { unknown, lobby, loading, gameplay, pause };

constexpr screen decode_screen(std::uint32_t value) noexcept
{
    switch (value)
    {
        case 1: return screen::loading;
        case 2: return screen::gameplay;
        case 3: return screen::lobby;
        case 4: return screen::pause;
        default: return screen::unknown;
    }
}


inline std::optional<screen> transition(std::string_view line) noexcept
{
    if (line.ends_with('\r')) line.remove_suffix(1);
    if (line.size() < 15 || line[2] != '/' || line[5] != ' ' || line[8] != ':' ||
        line[11] != ':' || line[14] != ' ') return {};
    for (unsigned i : {0u,1u,3u,4u,6u,7u,9u,10u,12u,13u})
        if (line[i] < '0' || line[i] > '9') return {};
    line.remove_prefix(15);
    constexpr std::string_view prefix = "ChangeGameUIState: CSGO_GAME_UI_STATE_";
    if (!line.starts_with(prefix)) return {};
    line.remove_prefix(prefix.size());
    const auto sep = line.find(" -> ");
    if (sep == line.npos || sep == 0 || line.substr(0,sep).find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789") != line.npos) return {};
    line.remove_prefix(sep + 4);
    if (line == "CSGO_GAME_UI_STATE_MAINMENU") return screen::lobby;
    if (line == "CSGO_GAME_UI_STATE_LOADINGSCREEN") return screen::loading;
    if (line == "CSGO_GAME_UI_STATE_INGAME") return screen::gameplay;
    if (line == "CSGO_GAME_UI_STATE_PAUSEMENU") return screen::pause;
    return screen::unknown;
}




constexpr screen live_screen(bool loading, bool pause, bool lobby, bool local_session) noexcept
{
    if (loading) return screen::loading;
    if (pause) return screen::pause;
    if (lobby) return screen::lobby;
    return local_session ? screen::gameplay : screen::unknown;
}

constexpr bool captured_cursor(bool cursor_reported, bool shown, bool clipped) noexcept
{
    return cursor_reported && (!shown || clipped);
}

constexpr bool blocks_gameplay(screen state, bool cursor_free, bool modal, bool team_select, bool match_ended) noexcept
{
    return state == screen::loading || (cursor_free && (state == screen::lobby || state == screen::pause ||
                                                        modal || team_select || match_ended));
}

constexpr bool buy_can_open(bool confirmed_open, bool captured) noexcept
{
    return !confirmed_open && captured;
}

constexpr bool popup_backdrop(std::string_view id) noexcept
{
    return id == "BlurBackground" || id == "DimBackground";
}

constexpr bool video_notice(std::string_view title) noexcept
{
    return title == "#PlayMenu_GraphicsDriverWarning_Title" || title == "#SettingsRecommendation" ||
           title == "Warning: Graphics Driver Out-of-Date" || title == "Settings Recommendation" ||
           title == "Внимание: драйвер видеокарты устарел" || title == "Рекомендации по настройкам";
}

constexpr bool ordinary_disconnect(std::string_view title, std::string_view reason) noexcept
{
    if (title != "#SFUI_Disconnect_Title" && title != "Disconnected" && title != "Вы отключены")
        return false;

    constexpr std::string_view allowed[]{
        "#GameUI_Disconnect_ConnectionLost", "Connection lost.", "Соединение потеряно.",
        "#GameUI_Disconnect_ConnectionTimedout", "#GameUI_Disconnect_TimedOut",
        "Unable to establish a connection with the gameserver.", "Не удаётся установить соединение с сервером игры.",
        "#GameUI_Disconnect_ConnectionFailure", "Connection failure", "Сбой соединения.",
        "#GameUI_Disconnect_Kicked", "Kicked by server.", "Пользователь выгнан с сервера.",
        "#Player_DisconnectReason_VotedOff", "Voted off", "игрока выгнали голосованием",
        "#SFUI_SessionError_Kicked", "You have been kicked from the session.", "Вы были исключены из игры.",
    };
    for (auto text : allowed) if (reason == text) return true;
    return false;
}

constexpr bool notice_ok(std::string_view value) noexcept
{
    return value == "#OK" || value == "#UI_OK" || value == "OK" || value == "Ok" || value == "ОК";
}

constexpr bool buy_menu_matches_step(bool opening, bool menu_open) noexcept
{
    return opening != menu_open;
}
constexpr bool item_digit(std::size_t already_sent, std::size_t remaining) noexcept
{
    return already_sent >= 2 && already_sent % 2 == 0 && remaining > 1;
}

struct pause_lease
{
    using clock = std::chrono::steady_clock;
    enum class command { none, request_open, request_close };
    bool interactive{}, requested{}, acknowledged{};
    clock::time_point deadline{};

    command update(bool open, bool focused, bool manual_escape, bool cursor_hidden,
                   screen observed, clock::time_point now) noexcept
    {
        const bool entering = open && !interactive;
        interactive = open;
        if (!focused || manual_escape || observed == screen::lobby ||
            observed == screen::loading)
        {
            requested = acknowledged = false;
            return command::none;
        }
        if (requested && !acknowledged && now > deadline) requested = false;
        if (requested && observed == screen::pause && !cursor_hidden) acknowledged = true;
        if (acknowledged && (observed != screen::pause || cursor_hidden)) requested = acknowledged = false;
        if (!open)
        {
            const bool close = requested && acknowledged && observed == screen::pause;
            requested = acknowledged = false;
            return close ? command::request_close : command::none;
        }


        if (entering && cursor_hidden && observed != screen::pause)
            return command::request_open;
        return command::none;
    }
    void sent_open(clock::time_point now) noexcept
    {
        requested = true;
        deadline = now + std::chrono::seconds(1);
    }
};
}
