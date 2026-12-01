#include <stdafx.hpp>
#include <features/misc/match_flow.hpp>
#include <features/misc/buy_loadout.hpp>
#include <config/misc.hpp>
#include <config/settings.hpp>
#include <diagnostics/journal.hpp>
#include <foundation/identity.hpp>
#include <game/input/bindings.hpp>
#include <game/memory/bound_services.hpp>
#include <game/memory/remote_pointer.hpp>
#include <game/state/level.hpp>
#include <game/state/services.hpp>
#include <platform/windows/input.hpp>
#include <render/presentation.hpp>

#include <array>
#include <game/state/runtime.hpp>

namespace features::misc
{
namespace
{
using clock = std::chrono::steady_clock;

constexpr std::string_view k_play_button{"MainMenuNavBarPlay"};
constexpr std::string_view k_play_root{"JsPlay"};
constexpr std::string_view k_switch_team{"MainMenuNavBarSwitchTeams"};
constexpr std::string_view k_popup_message{"MessageLabel"};
constexpr std::array<std::string_view,2> k_manual_tabs{"Play-listen","PlayWorkshop"};
constexpr std::string_view k_matchmaking_tab{"Play-official"};
constexpr std::string_view k_mode_container{"GameModeSelectionRadios"};
constexpr std::string_view k_start_button{"StartMatchBtn"};
constexpr std::string_view k_cancel_search{"PartyCancelBtn"};
constexpr std::string_view k_accept_button{"AcceptMatchBtn"};
constexpr std::string_view k_accept_popup{"id-accept-match"};
constexpr std::string_view k_team_t{"BtnSelectTeam-TERRORIST"};
constexpr std::string_view k_team_ct{"BtnSelectTeam-CT"};
constexpr std::string_view k_team_menu{"TeamSelectMenu"};
constexpr std::string_view k_exit_game{"MainMenuNavBarExitGame"};
constexpr std::string_view k_menu_root{"MainMenu"};
constexpr std::string_view k_pause_mode{"MainMenuRootPanel--PauseMenuMode"};
constexpr std::string_view k_loading{"LoadingScreenContents"};
constexpr std::string_view k_resume{"MainMenuNavBarResumeGame"};
constexpr std::string_view k_buy_money{"BuyMenuMoney"};
constexpr std::string_view k_buy_button{"BuyButton"};
constexpr std::string_view k_buy_menu{"BuyMenu"};
constexpr std::string_view k_item_name{"ItemName"};
constexpr std::string_view k_title{"TitleLabel"};
constexpr std::string_view k_buttons{"ButtonContainer"};
constexpr std::string_view k_search_status{"MatchStatusSearching"};
constexpr std::string_view k_popup_manager{"PopupManager"};
constexpr std::array<std::string_view, 4> k_popup_closers{"PopupRankUpRedemptionStoreClose", "id-close-button",
                                                          "AcknowledgeItemBtn", "InspectCloseBtn"};
constexpr std::string_view k_end_of_match{"EndOfMatch"};
constexpr int k_match_ended_phase = 5;

[[nodiscard]] std::vector<std::string> watched_ids()
{
    std::vector<std::string> ids{
        std::string{k_play_button},   std::string{k_matchmaking_tab}, std::string{k_start_button},
        std::string{k_cancel_search}, std::string{k_accept_button},   std::string{k_team_t},
        std::string{k_team_ct},       std::string{k_team_menu}, std::string{k_exit_game},
        std::string{k_menu_root}, std::string{k_play_root}, std::string{k_loading}, std::string{k_search_status},    std::string{k_end_of_match},
        std::string{k_popup_manager}, std::string{k_resume}, std::string{k_buy_money}, std::string{k_buy_button},
        std::string{k_title}, std::string{k_buttons}, std::string{k_popup_message}, std::string{k_switch_team}, "TeamJoinError"};
    for (const auto id : k_manual_tabs) ids.emplace_back(id);
    for (const auto closer : k_popup_closers)
        if (std::ranges::find(ids, closer) == ids.end())
            ids.emplace_back(closer);
    for (int mode = 0; mode < static_cast<int>(match_logic::game_mode::count); ++mode)
        ids.emplace_back(match_logic::mode_panel_id(static_cast<match_logic::game_mode>(mode)));
    return ids;
}



std::string caption(std::uintptr_t panel)
{
    const auto& p = game::bound_memory().process;
    const auto client = p.load<game::panorama::panel_header>(panel).client;
    if (!game::is_user_pointer(client)) return {};
    const auto vtable = p.load<std::uintptr_t>(client);
    if (!game::is_user_pointer(vtable)) return {};
    constexpr std::array<std::uint8_t, 19> k_label_head{
        0x48,0x8B,0x89,0x80,0x00,0x00,0x00,0x48,0x85,0xC9,0x74,0x07,0x48,0x8B,0x01,0x48,0xFF,0x60,0x18};
    std::array<std::uint8_t, k_label_head.size()> code{};
    const auto getter = p.load<std::uintptr_t>(vtable + 0x2b0);
    if (!p.copy(getter, code.data(), code.size()) || code != k_label_head) return {};
    const auto str = p.load<std::uintptr_t>(client + 0x80);
    if (!game::is_user_pointer(str)) return {};
    const auto native = p.load<std::uintptr_t>(str);
    if (!game::is_user_pointer(native)) return {};

    std::array<std::uint8_t, 19> text_code{};
    const auto text_getter = p.load<std::uintptr_t>(native + 0x18);
    if (!p.copy(text_getter, text_code.data(), text_code.size())) return {};
    constexpr std::array<std::uint8_t, 19> expect{
        0x48,0x8B,0x51,0x10,0x48,0x8D,0x05,0,0,0,0,0x48,0x85,0xD2,0x48,0x0F,0x45,0xC2,0xC3};
    std::fill(text_code.begin()+7, text_code.begin()+11, 0);
    if (text_code != expect) return {};
    const auto data = p.load<std::uintptr_t>(str + 0x10);
    return game::is_user_pointer(data) ? p.load_text(data, 180) : std::string{};
}

std::vector<std::uintptr_t> children(std::uintptr_t panel, std::size_t limit)
{
    const auto& p = game::bound_memory().process;
    const auto count = p.load<std::int32_t>(panel + 0x28);
    const auto data = p.load<std::uintptr_t>(panel + 0x30);
    if (count <= 0 || static_cast<std::size_t>(count) > limit || !game::is_user_pointer(data)) return {};
    std::vector<std::uintptr_t> result(static_cast<std::size_t>(count));
    if (!p.copy(data, result.data(), result.size()*sizeof(result.front()))) return {};
    std::erase_if(result, [&](const auto item) {
        return !game::is_user_pointer(item) || p.load<game::panorama::panel_header>(item).parent != panel;
    });
    return result;
}

bool inside(std::uintptr_t panel, std::uintptr_t root)
{
    const auto& p = game::bound_memory().process;
    for (int depth=0; depth<24 && game::is_user_pointer(panel); ++depth)
    {
        if (panel == root) return true;
        panel = p.load<game::panorama::panel_header>(panel).parent;
    }
    return false;
}

std::string button_caption(std::uintptr_t button, int depth=0)
{
    if (auto text = caption(button); !text.empty()) return text;
    if (depth >= 3) return {};
    for (const auto child : children(button, 8))
        if (auto text = button_caption(child, depth + 1); !text.empty()) return text;
    return {};
}



ui_session::screen native_screen()
{
    const auto& memory = game::bound_memory();
    const auto& p = memory.process;
    const auto module = memory.modules.client;
    struct state_cache { DWORD pid{}; std::uintptr_t module{}, field{}; clock::time_point retry{}; };
    static state_cache cache{};
    if (cache.pid != p.process_id() || cache.module != module) cache = {p.process_id(), module};
    const auto now = clock::now();
    if (module && !cache.field && now >= cache.retry)
    {
        cache.retry = now + std::chrono::seconds(30);
        std::size_t matches{};
        const auto wrapper = p.scan_unique_code_signature(module,
            "48 83 EC 58 E8 ? ? ? ? 48 8B C8 E8 ? ? ? ? 83 F8 04 77 ? 48 8D 0D ? ? ? ? 48 98", matches);
        if (!wrapper || matches != 1) return ui_session::screen::unknown;
        constexpr std::array expected{"CSGO_GAME_UI_STATE_INVALID","CSGO_GAME_UI_STATE_LOADINGSCREEN",
            "CSGO_GAME_UI_STATE_INGAME","CSGO_GAME_UI_STATE_MAINMENU","CSGO_GAME_UI_STATE_PAUSEMENU"};
        constexpr std::array<std::uintptr_t, 5> leads{0x16,0x24,0x30,0x3c,0x48};
        constexpr std::array<std::uint8_t,3> lea_rcx{0x48,0x8d,0x0d}, lea_rax{0x48,0x8d,0x05};
        for (std::size_t i=0; i<leads.size(); ++i)
        {
            const auto lea = wrapper + leads[i];
            if (p.load<std::array<std::uint8_t,3>>(lea) != lea_rcx ||
                p.load_text(p.decode_rip(lea), 40) != expected[i])
                return ui_session::screen::unknown;
        }
        const auto instance_getter = p.decode_rip(wrapper + 4, 1, 5);
        const auto field_getter = p.decode_rip(wrapper + 12, 1, 5);
        constexpr std::array<std::uint8_t,7> mov_field{0x8b,0x81,0xc0,0x01,0,0,0xc3};
        if (p.load<std::array<std::uint8_t,3>>(instance_getter) != lea_rax ||
            p.load<std::uint8_t>(instance_getter + 7) != 0xc3 ||
            p.load<std::array<std::uint8_t,7>>(field_getter) != mov_field)
            return ui_session::screen::unknown;
        const auto field = p.decode_rip(instance_getter) + 0x1c0;
        const auto size = p.module_image_size(module);
        if (!size || field < module || field-module >= size - sizeof(std::uint32_t))
            return ui_session::screen::unknown;
        cache.field = field;
    }
    return cache.field ? ui_session::decode_screen(p.load<std::uint32_t>(cache.field)) : ui_session::screen::unknown;
}



match_logic::selection selected_state(const game::panorama::runtime& runtime, std::uintptr_t panel)
{
    using enum match_logic::selection;
    if (!game::panorama::is_panel(runtime, panel)) return unknown;
    const auto& p = game::bound_memory().process;
    const auto fn = p.load<std::uintptr_t>(runtime.ui_panel_vtable + 0x600);
    constexpr std::array<std::uint8_t,13> expected{
        0x0F,0xBF,0x81,0x20,0x02,0,0,0xC1,0xE8,0x06,0x24,0x01,0xC3};
    std::array<std::uint8_t,expected.size()> code{};
    std::uint16_t bits{};
    if (!p.copy(fn, code.data(), code.size()) || code != expected ||
        !p.copy(panel + 0x220, &bits, sizeof(bits))) return unknown;
    return bits & (1u << 6) ? match_logic::selection::selected : clear;
}

bool enabled_panel(const game::panorama::runtime& runtime, std::uintptr_t panel)
{
    if (!game::panorama::is_panel(runtime, panel)) return false;
    const auto& p = game::bound_memory().process;
    const auto fn = p.load<std::uintptr_t>(runtime.ui_panel_vtable + 0x638);
    constexpr std::array<std::uint8_t,16> expected{
        0xB8,0x08,0x01,0,0,0x66,0x85,0x81,0x20,0x02,0,0,0x0F,0x94,0xC0,0xC3};
    std::array<std::uint8_t,expected.size()> code{};
    std::uint16_t bits{};
    return p.copy(fn, code.data(), code.size()) && code == expected &&
           p.copy(panel + 0x220, &bits, sizeof(bits)) && (bits & 0x108) == 0;
}



std::optional<bool> native_team_selector()
{
    const auto& memory = game::bound_memory();
    const auto& p = memory.process;
    const auto module = memory.modules.client;
    struct state_cache { DWORD pid{}; std::uintptr_t module{}, field{}; clock::time_point retry{}; };
    static state_cache cache{};
    if (cache.pid != p.process_id() || cache.module != module) cache = {p.process_id(), module};
    const auto now = clock::now();
    if (module && !cache.field && now >= cache.retry)
    {
        cache.retry = now + std::chrono::seconds(30);
        std::size_t count{};
        const auto handler = p.scan_unique_code_signature(module,
            "48 8B 4F 08 40 0F B6 D5 48 8B 01 FF 90 08 01 00 00 90 40 88 2D ? ? ? ? E8", count);
        if (!handler || count != 1) return {};
        const auto field = p.decode_rip(handler + 18, 3, 7);
        const auto size = p.module_image_size(module);
        if (!size || field < module || field-module >= size) return {};
        cache.field = field;
    }
    std::uint8_t raw{};
    if (!cache.field || !p.copy(cache.field, &raw, sizeof(raw)) || raw > 1) return {};
    return raw != 0;
}

struct rules_cache
{
    std::mutex mutex{};
    game_rules_state state{};
    clock::time_point next{};
    std::uintptr_t proxy{};
    std::shared_ptr<const std::string> level{};
    std::uint32_t process_id{};
};

[[nodiscard]] rules_cache& rules()
{
    static rules_cache value{};
    return value;
}
}

game_rules_state read_game_rules()
{
    auto& cache = rules();
    std::scoped_lock lock(cache.mutex);
    const auto now = clock::now();
    const auto level = game::level().name();
    const auto process_id = game::bound_memory().process.process_id();
    if (process_id != cache.process_id || static_cast<bool>(level) != static_cast<bool>(cache.level) ||
        (level && cache.level && *level != *cache.level))
    {
        cache.proxy = 0;
        cache.state = {};
        cache.next = {};
        cache.level = level;
        cache.process_id = process_id;
    }
    if (now < cache.next)
        return cache.state;
    cache.next = now + std::chrono::milliseconds(60);
    const auto& process = game::bound_memory().process;
    const auto offset = SCHEMA("C_CSGameRulesProxy", "m_pGameRules"_id);
    auto rules_ptr = cache.proxy && offset > 0 ? process.load<std::uintptr_t>(cache.proxy + offset) : 0;
    if (!game::is_user_pointer(rules_ptr) || !process.load<std::uintptr_t>(rules_ptr))
    {
        cache.proxy = 0;
        if (offset > 0)
            for (const auto& entity : *game::entity_index().all())
            {
                if (entity.schema_id != "C_CSGameRulesProxy"_id) continue;
                rules_ptr = process.load<std::uintptr_t>(entity.ptr + offset);
                if (game::is_user_pointer(rules_ptr) && process.load<std::uintptr_t>(rules_ptr))
                {
                    cache.proxy = entity.ptr;
                    break;
                }
            }
    }
    game_rules_state state{};
    if (cache.proxy)
    {
        state.valid = true;
        state.freeze = process.load<bool>(rules_ptr + SCHEMA("C_CSGameRules", "m_bFreezePeriod"_id));
        std::uint8_t warmup{};
        const auto warmup_offset = SCHEMA("C_CSGameRules", "m_bWarmupPeriod"_id);
        state.warmup_known = warmup_offset > 0 &&
            process.copy(rules_ptr + warmup_offset, &warmup, sizeof(warmup)) && warmup <= 1;
        state.warmup = state.warmup_known && warmup == 1;
        const auto round_offset = SCHEMA("C_CSGameRules", "m_fRoundStartTime"_id);
        state.round_start_known = round_offset > 0 &&
            process.copy(rules_ptr + round_offset, &state.round_start, sizeof(state.round_start)) &&
            std::isfinite(state.round_start) && state.round_start > 0.0f;
        state.phase = process.load<std::int32_t>(rules_ptr + SCHEMA("C_CSGameRules", "m_gamePhase"_id));
        state.rounds = process.load<std::int32_t>(rules_ptr + SCHEMA("C_CSGameRules", "m_totalRoundsPlayed"_id));
        state.match_ended = state.phase == k_match_ended_phase;
    }
    cache.state = state;
    return state;
}

match_flow_t::match_flow_t()
    : m_resolver(std::make_unique<game::panorama::resolver>())
    , m_catalog(watched_ids())
{
}

match_flow_t::~match_flow_t() = default;

match_flow_t& match_flow()
{
    static match_flow_t value{};
    return value;
}

match_logic::observation match_flow_t::observe(const game::panorama::runtime& runtime, const clock::time_point now,
                                              ui_session::screen native)
{
    const auto snapshot = config::get_runtime_snapshot();
    const auto& cfg = snapshot->general.m_walk_bot;
    match_logic::observation seen{};
    const auto& process = game::bound_memory().process;
    const auto controller = process.load<std::uintptr_t>(game::bound_addresses().local_player_controller);
    const auto team_offset = SCHEMA("C_BaseEntity", "m_iTeamNum"_id);
    const auto team_byte = controller && team_offset > 0
        ? process.load<std::uint8_t>(controller + team_offset, 0xff) : std::uint8_t{0xff};
    seen.team = team_byte <= 3 ? team_byte : -1;
    CURSORINFO cursor{sizeof(CURSORINFO)};
    const bool cursor_known = ::GetCursorInfo(&cursor) != FALSE;
    seen.cursor_free = cursor_known && (cursor.flags & CURSOR_SHOWING);
    const auto local = game::local_player().snapshot();
    const bool active_player = local && local->controller == controller && local->alive;
    const bool loading_panel = !active_player && m_catalog.visible(runtime, k_loading);
    const auto resume = seen.cursor_free ? m_catalog.visible(runtime, k_resume, k_menu_root) : 0;
    bool pause = false;
    if (resume)
        for (const auto root : m_catalog.panels(runtime, k_menu_root))
            if (inside(resume, root) && game::panorama::panel_has_class_strict(root, runtime, k_pause_mode))
                pause = true;

    m_play_target = 0;
    for (const auto play : m_catalog.panels(runtime, k_play_button))
        if (game::panorama::has_ancestor(play, k_menu_root) &&
            !game::panorama::panel_has_class_strict(play, runtime, "pausemenu-navbar__btn-small--hidden") &&
            game::panorama::inspect_geometry(runtime, play))
        {
            m_play_target = play;
            break;
        }
    seen.main_menu = m_play_target && enabled_panel(runtime, m_play_target);
    const bool native_picker = (native == ui_session::screen::gameplay || native == ui_session::screen::pause) &&
                               cfg.auto_rejoin && native_team_selector().value_or(false);

    const bool buy_open = seen.cursor_free && active_player && !pause && !native_picker &&
        (m_catalog.visible(runtime, k_buy_money) || (cfg.auto_buy && visible_buy_button(runtime)));
    m_buy_open_at.store(buy_open ? now.time_since_epoch().count() : 0, std::memory_order_release);
    const bool lobby = seen.main_menu && !buy_open && (!controller || (seen.cursor_free && !active_player));
    const auto scene = native == ui_session::screen::unknown
        ? ui_session::live_screen(loading_panel && !lobby, pause, lobby, controller != 0) : native;
    publish_screen(scene, now);
    seen.loading = scene == ui_session::screen::loading;
    seen.in_game = scene == ui_session::screen::gameplay || scene == ui_session::screen::pause;
    seen.pause_menu = scene == ui_session::screen::pause;
    if (seen.in_game != m_in_game)
    {
        m_in_game = seen.in_game;
        if (seen.in_game)
        {
            m_joined_at = now;
            const auto spread = std::clamp(cfg.disconnect_spread, 0, 100) / 100.0f;
            m_seconds_limit = static_cast<float>(cfg.disconnect_minutes) * 60.0f *
                              (1.0f + std::uniform_real_distribution<float>(0.0f, spread)(m_random));
        }
    }
    seen.seconds_on_server = seen.in_game ? std::chrono::duration<float>(now - m_joined_at).count() : 0.0f;
    if (seen.in_game && controller)
    {
        seen.score = process.load<std::int32_t>(controller + SCHEMA("CCSPlayerController", "m_iScore"_id));
        seen.match_ended = read_game_rules().match_ended;
    }

    m_top_popup = seen.cursor_free || !seen.in_game ? top_popup(runtime, seen.in_game) : 0;
    seen.popup = m_top_popup != 0;
    seen.dismissible = seen.popup && m_popup_close != 0;
    const auto play_root = !seen.in_game && seen.main_menu ? m_catalog.visible(runtime, k_play_root, k_menu_root) : 0;
    seen.play_menu = play_root && selected_state(runtime, m_play_target) == match_logic::selection::selected;
    const auto play_item = [&](std::string_view id, std::string_view parent = k_play_root)
    {
        const auto panel = seen.play_menu ? m_catalog.visible(runtime, id, parent) : 0;
        return panel && inside(panel, play_root) ? panel : std::uintptr_t{};
    };
    m_official_target = play_item(k_matchmaking_tab);
    seen.official = selected_state(runtime, m_official_target);
    seen.manual_play = play_root && game::panorama::panel_has_class_strict(play_root, runtime, "directchallenge");
    for (const auto id : k_manual_tabs)
        seen.manual_play |= selected_state(runtime, play_item(id)) == match_logic::selection::selected;
    const auto desired = static_cast<match_logic::game_mode>(std::clamp(cfg.game_mode, 0, 4));
    m_mode_target = play_item(match_logic::mode_panel_id(desired), k_mode_container);
    if (!enabled_panel(runtime, m_mode_target) || game::panorama::panel_has_class(m_mode_target, runtime, "locked"))
        seen.desired_mode = match_logic::selection::unknown;
    else
        seen.desired_mode = selected_state(runtime, m_mode_target);
    m_start_target = play_item(k_start_button);
    for (const auto panel : m_catalog.panels(runtime, k_search_status))
        if (game::panorama::has_ancestor(panel, k_menu_root) && game::panorama::panel_flag_visible(panel) &&
            !game::panorama::panel_has_class(panel, runtime, "hidden"))
            seen.searching = true;
    seen.searching |= enabled_panel(runtime, play_item(k_cancel_search));
    seen.start_visible = !seen.searching && enabled_panel(runtime, m_start_target);
    seen.accept_visible = seen.popup && m_popup_accept != 0;
    const auto team_menu = seen.in_game ? m_catalog.visible(runtime, k_team_menu) : 0;
    const auto team_t = team_menu ? m_catalog.visible(runtime, k_team_t, k_team_menu) : 0;
    const auto team_ct = team_menu ? m_catalog.visible(runtime, k_team_ct, k_team_menu) : 0;
    seen.observed_preference = cfg.team == 1 ? 3 : cfg.team == 0 ? 2 : 0;
    const auto preferred = seen.observed_preference == 3 ? team_ct : seen.observed_preference == 2 ? team_t : 0;
    seen.team_select = seen.in_game && !seen.loading && !seen.popup && native_picker;
    seen.preferred_team_available = enabled_panel(runtime, preferred) &&
        !game::panorama::panel_has_class(preferred, runtime, "Disabled") &&
        !game::panorama::panel_has_class(preferred, runtime, "disabled");
    seen.team_join_error = seen.team_select && m_catalog.visible(runtime, "TeamJoinError", k_team_menu) != 0;
    m_switch_target = seen.pause_menu ? m_catalog.visible(runtime, k_switch_team, k_menu_root) : 0;
    seen.switch_team_visible = enabled_panel(runtime, m_switch_target) &&
        !game::panorama::panel_has_class(m_switch_target, runtime, "pausemenu-navbar__btn-small--hidden");
    if (seen.in_game && cfg.auto_rejoin)
    {
        const auto type = game::variables().get<std::int32_t>(CONVAR("game_type"_id));
        const auto mode = game::variables().get<std::int32_t>(CONVAR("game_mode"_id));
        seen.switch_team_allowed = CONVAR("game_type"_id) && CONVAR("game_mode"_id) &&
            !game::input_bindings().text_entry_active() && ((type == 1 && mode == 2) || (type == 0 && mode == 0));
    }
    seen.match_ended = seen.match_ended || (seen.in_game && m_catalog.visible(runtime, k_end_of_match) != 0);
    return seen;
}

std::uintptr_t match_flow_t::top_popup(const game::panorama::runtime& runtime, bool in_game)
{
    m_popup_close = m_popup_accept = 0;
    const auto managers = m_catalog.panels(runtime, k_popup_manager);
    for (const auto root : {std::string_view{"GlobalPopups"}, in_game ? std::string_view{"Hud"} : k_menu_root})
        for (const auto manager : managers)
        {
            if (!game::panorama::has_ancestor(manager, root)) continue;
            const auto stack = children(manager, 256);
            for (auto it = stack.rbegin(); it != stack.rend(); ++it)
            {
                const auto dialog = *it;
                if (ui_session::popup_backdrop(game::panorama::panel_id(dialog)) ||
                    !game::panorama::inspect_geometry(runtime, dialog)) continue;
                if (const auto accept = m_catalog.visible(runtime, k_accept_button, k_accept_popup);
                    accept && inside(accept, dialog)) m_popup_accept = accept;
                for (const auto closer : k_popup_closers)
                    for (const auto button : m_catalog.panels(runtime, closer))
                        if (!m_popup_close && inside(button, dialog) &&
                            game::panorama::inspect_geometry(runtime, button))
                            m_popup_close = button;



                if (!m_popup_close)
                    for (const auto title : m_catalog.panels(runtime, k_title))
                        if (inside(title, dialog))
                        {
                            const auto heading = caption(title);
                            bool disconnect{};
                            if (!in_game)
                                for (const auto message : m_catalog.panels(runtime, k_popup_message))
                                    if (inside(message, dialog) && ui_session::ordinary_disconnect(heading, caption(message)))
                                        disconnect = true;
                            if (!disconnect && !ui_session::video_notice(heading)) continue;
                            std::uintptr_t ok{};
                            bool ambiguous{};
                            for (const auto container : m_catalog.panels(runtime, k_buttons))
                                if (inside(container, dialog))
                                    for (const auto button : children(container, 12))
                                        if (game::panorama::panel_id(button).starts_with("Button") &&
                                            game::panorama::inspect_geometry(runtime, button) &&
                                            ui_session::notice_ok(button_caption(button)))
                                        {
                                            if (ok) ambiguous = true;
                                            ok = button;
                                        }
                            if (!ambiguous) m_popup_close = ok;
                            break;
                        }
                return dialog;
            }
        }
    return 0;
}

void match_flow_t::publish_screen(ui_session::screen value, clock::time_point now)
{
    m_screen.store(value, std::memory_order_relaxed);
    m_screen_at.store(now.time_since_epoch().count(), std::memory_order_release);
}

std::uintptr_t match_flow_t::visible_buy_button(const game::panorama::runtime& runtime,
                                               std::uint16_t definition) const
{
    std::uintptr_t unique{};
    for (const auto button : m_catalog.panels(runtime, k_buy_button))
    {

        if (!game::panorama::has_ancestor(button, k_buy_menu) ||
            !game::panorama::has_ancestor(button, "ItemButtons") ||
            !game::panorama::inspect_geometry(runtime, button))
            continue;
        if (!definition) return button;
        if (game::panorama::panel_has_class(button, runtime, "disabled") ||
            game::panorama::panel_has_class(button, runtime, "Disabled"))
            continue;
        bool in_category = false;
        for (const auto category : {"CategoryContainer1", "CategoryContainer2", "CategoryContainer3",
                                     "CategoryContainer4", "CategoryContainer5"})
            if (game::panorama::has_ancestor(button, category))
            {
                in_category = true;
                break;
            }
        if (!in_category) continue;
        for (const auto label : children(button, 16))
            if (game::panorama::panel_id(label) == k_item_name &&
                buy_logic::matches_menu_name(definition, caption(label)))
            {
                if (unique && unique != button) return 0;
                unique = button;
            }
    }
    return unique;
}

bool match_flow_t::start_click(const game::panorama::runtime& runtime, const std::uintptr_t panel, const HWND window)
{
    if (!panel || (::GetAsyncKeyState(VK_LBUTTON) & 0x8000))
        return false;
    std::uniform_real_distribution<float> spot(0.35f, 0.65f);
    const float fx = spot(m_random), fy = spot(m_random);
    const auto point = game::panorama::screen_point(runtime, panel, window, fx, fy);
    if (!point)
        return false;
    POINT saved{};
    m_click.saved_valid = ::GetCursorPos(&saved) != FALSE;
    m_click.saved = saved;
    if (!::SetCursorPos(point->x, point->y))
        return false;
    m_click.popup = m_top_popup;
    m_click_in_game = m_in_game;
    m_click.panel = panel;
    m_click.fx = fx; m_click.fy = fy;
    m_click.id = game::panorama::panel_id(panel);
    m_click.window = window;
    m_click.target = *point;
    m_click.started = clock::now();
    m_click.step = click::phase::moved;
    return true;
}

void match_flow_t::publish_input_hold(bool held)
{
    m_holds_input.store(held ? clock::now().time_since_epoch().count() : 0, std::memory_order_release);
}

void match_flow_t::cancel_unpressed_click()
{

    if (m_click.pending == action::open_team_selector) m_memory.team_menu_requested = false;
    if (m_click.pending == action::exit_to_menu) m_memory.exit_pressed = false;
    if (m_click.spawn_buy)
    {
        m_click = {};
        return;
    }
    diagnostics::emit(diagnostics::event::matchflow_missing, diagnostics::severity::warning,
                      diagnostics::code_domain::mode, 100u + static_cast<std::uint32_t>(m_click.pending));
    m_click = {};
}

void match_flow_t::advance_click(bool allow_press)
{
    auto& gateway = platform::windows::bound_input();


    if (m_click.step != click::phase::idle &&
        clock::now() - m_click.started > std::chrono::milliseconds(2000))
    {
        if (m_click.step == click::phase::pressed)
            (void)gateway.pointer(0, 0, platform::windows::pointer_action::primary_up);

        if (m_click.step == click::phase::moved) cancel_unpressed_click();
        else m_click = {};
        return;
    }
    switch (m_click.step)
    {
        case click::phase::moved:
        {
            POINT cursor{};
            const auto& runtime = m_resolver->get();
            const auto current_popup = top_popup(runtime, m_click_in_game);
            const auto target = game::panorama::screen_point(runtime, m_click.panel, m_click.window, m_click.fx, m_click.fy);
            const auto mode = native_screen();
            const auto opposite_scene = m_click_in_game ? mode == ui_session::screen::lobby :
                mode == ui_session::screen::gameplay || mode == ui_session::screen::pause;
            bool stale_match_click{};
            switch (m_click.pending)
            {
                case action::open_play:
                case action::open_matchmaking:
                case action::pick_mode:
                case action::start_search:
                case action::accept_match:
                case action::open_team_selector:
                {
                    const auto config_now = config::get_runtime_snapshot();
                    if (!allow_press || !config_now || !config_now->general.m_walk_bot.auto_rejoin)
                    {
                        stale_match_click = true;
                        break;
                    }
                    const auto& cfg = config_now->general.m_walk_bot;
                    const auto fresh = observe(runtime, clock::now(), mode);
                    match_logic::settings rules{};
                    rules.rejoin = true;
                    rules.mode = static_cast<match_logic::game_mode>(std::clamp(cfg.game_mode, 0, 4));
                    rules.team = cfg.team == 0 ? 2 : cfg.team == 1 ? 3 : 0;
                    auto decision = m_memory;
                    if (m_click.pending == action::open_team_selector) decision.team_menu_requested = false;
                    const auto button = [&] {
                        switch (m_click.pending)
                        {
                            case action::open_play: return m_play_target;
                            case action::open_matchmaking: return m_official_target;
                            case action::pick_mode: return m_mode_target;
                            case action::start_search: return m_start_target;
                            case action::accept_match: return m_popup_accept;
                            case action::open_team_selector: return m_switch_target;
                            default: return std::uintptr_t{};
                        }
                    }();
                    stale_match_click = match_logic::decide(fresh, rules, decision) != m_click.pending ||
                                        button != m_click.panel ||
                                        (m_click.pending == action::open_matchmaking && !enabled_panel(runtime, button));
                    break;
                }
                default: break;
            }
            const auto purchase = m_click.spawn_buy;
            const auto local = purchase ? game::local_player().snapshot() : nullptr;
            const bool stale_purchase = purchase &&
                (m_spawn_buy.load(std::memory_order_acquire) != purchase ||
                 mode != ui_session::screen::gameplay || current_popup ||
                 !local || !local->alive || local->team != static_cast<int>((purchase >> 16) & 0xff) ||
                 visible_buy_button(runtime, static_cast<std::uint16_t>(purchase)) != m_click.panel ||
                 !target || ::GetAncestor(::WindowFromPoint(*target), GA_ROOT) != m_click.window);
            if (stale_match_click || stale_purchase || m_click.popup != current_popup || (current_popup && m_click.panel != m_popup_close &&
                m_click.panel != m_popup_accept) || opposite_scene || mode == ui_session::screen::loading ||
                (::GetAsyncKeyState(VK_LBUTTON) & 0x8000) ||
                !allow_press || render::menu_open() || game::panorama::active_root_window() != m_click.window || !::GetCursorPos(&cursor) ||
                std::abs(cursor.x - m_click.target.x) > 2 || std::abs(cursor.y - m_click.target.y) > 2 ||
                m_click.id.empty() || game::panorama::panel_id(m_click.panel) != m_click.id ||
                !target || std::abs(target->x - cursor.x) > 2 || std::abs(target->y - cursor.y) > 2)
            {
                cancel_unpressed_click();
                return;
            }
            if (gateway.pointer(0, 0, platform::windows::pointer_action::primary_down))
                m_click.step = click::phase::pressed;
            else
                cancel_unpressed_click();
            return;
        }
        case click::phase::pressed:
        {
            if (!gateway.pointer(0, 0, platform::windows::pointer_action::primary_up))
                return;
            POINT cursor{};
            if (m_click.spawn_buy)
                m_spawn_buy_clicked.store(m_click.spawn_buy, std::memory_order_release);
            else
                diagnostics::emit(diagnostics::event::matchflow_action, diagnostics::severity::information,
                                  diagnostics::code_domain::mode, static_cast<std::uint32_t>(m_click.pending));
            if (m_click.saved_valid && game::panorama::active_root_window() == m_click.window &&
                ::GetCursorPos(&cursor) && std::abs(cursor.x - m_click.target.x) <= 2 &&
                std::abs(cursor.y - m_click.target.y) <= 2)
                ::SetCursorPos(m_click.saved.x, m_click.saved.y);
            m_click = {};
            return;
        }
        case click::phase::idle:
            return;
    }
}

void match_flow_t::tap_escape()
{
    if (platform::windows::bound_input().key(VK_ESCAPE, true))
    {
        m_escape_held = true;
        m_escape_release =
            clock::now() + std::chrono::milliseconds(std::uniform_int_distribution<int>(45, 85)(m_random));
    }
}

void match_flow_t::release_escape(const bool now_anyway)
{
    if (!m_escape_held)
        return;
    const auto now = clock::now();
    if (!now_anyway && now < m_escape_release)
        return;
    if (platform::windows::bound_input().key(VK_ESCAPE, false) ||
        now - m_escape_release > std::chrono::seconds(2))
        m_escape_held = false;
}

bool match_flow_t::tap_team_key(const std::uint16_t key)
{
    if (!key || m_team_key)
        return false;
    if (!platform::windows::bound_input().key(key, true))
        return false;
    m_team_key = key;
    m_team_key_release =
        clock::now() + std::chrono::milliseconds(std::uniform_int_distribution<int>(45, 85)(m_random));
    return true;
}

void match_flow_t::release_team_key(const bool now_anyway)
{
    if (!m_team_key)
        return;
    const auto now = clock::now();
    if (!now_anyway && now < m_team_key_release)
        return;
    if (platform::windows::bound_input().key(m_team_key, false) ||
        now - m_team_key_release > std::chrono::seconds(2))
        m_team_key = 0;
}

bool match_flow_t::perform(const action next, const match_logic::observation& seen, const match_logic::settings& rules,
                           const game::panorama::runtime& runtime, const HWND window)
{
    const auto click_id = [&](const std::string_view id, const std::string_view ancestor = {})
    { return start_click(runtime, m_catalog.visible(runtime, id, ancestor), window); };
    switch (next)
    {
        case action::dismiss_popup:
            return m_popup_close && start_click(runtime, m_popup_close, window);
        case action::open_pause_menu:
        case action::open_team_pause:
            if (m_escape_held || (::GetAsyncKeyState(VK_ESCAPE) & 0x8000) ||
                observed_screen() != ui_session::screen::gameplay || seen.pause_menu)
                return false;
            tap_escape();
            return m_escape_held;
        case action::close_team_pause:
            if (m_escape_held || (::GetAsyncKeyState(VK_ESCAPE) & 0x8000) ||
                native_screen() != ui_session::screen::pause || !seen.pause_menu || seen.team_select)
                return false;
            tap_escape();
            return m_escape_held;
        case action::confirm_popup:
        case action::confirm_exit:
            return false;
        case action::open_play:
            return start_click(runtime, m_play_target, window);
        case action::open_matchmaking:
            return enabled_panel(runtime, m_official_target) && start_click(runtime, m_official_target, window);
        case action::pick_mode:
            return start_click(runtime, m_mode_target, window);
        case action::start_search:
            return start_click(runtime, m_start_target, window);
        case action::cancel_search:
            return false;
        case action::accept_match:
            return start_click(runtime, m_popup_accept, window);
        case action::pick_team:
        {
            if (!seen.team_select || seen.loading || !native_team_selector().value_or(false))
                return false;
            if (rules.team != seen.observed_preference) return false;
            const auto target = match_logic::selection_team(seen, rules.team);
            if (!target)
                return true;
            return tap_team_key(match_logic::selection_key(target));
        }
        case action::open_team_selector:
            return seen.switch_team_visible && start_click(runtime, m_switch_target, window);
        case action::dismiss_team_menu:
            return false;
        case action::exit_to_menu:
            return click_id(k_exit_game);
        case action::none:
            return true;
    }
    return false;
}

void match_flow_t::tick()
{
    const auto snapshot = config::get_runtime_snapshot();
    if (!snapshot)
        return;
    const auto& cfg = snapshot->general.m_walk_bot;
    const auto sample_now = clock::now();
    const bool rejoining = cfg.enabled && cfg.auto_rejoin;
    if (rejoining != m_was_rejoining)
    {
        m_memory = {};
        m_was_rejoining = rejoining;
        m_lobby_attempts = {};
    }
    const bool acting = cfg.enabled && (cfg.auto_rejoin || cfg.auto_disconnect);
    release_escape(!acting);
    release_team_key(!acting);
    if (!cfg.enabled && !render::menu_open() && m_click.step == click::phase::idle)
    {
        publish_input_hold(false);
        m_buy_open_at.store(0, std::memory_order_release);
        m_memory = {};
        m_in_game = false;
        m_joined_at = m_last_action = {};
        return;
    }
    if (m_click.step != click::phase::idle)
    {
        const bool purchase = m_click.spawn_buy != 0;
        advance_click(purchase ? cfg.enabled && cfg.auto_buy : acting);
        if (!purchase) publish_input_hold(true);
        return;
    }

    const auto native = native_screen();
    if (native != ui_session::screen::unknown) publish_screen(native, sample_now);
    const auto& runtime = m_resolver->get();
    if (!runtime.engine)
    {
        publish_input_hold(false);
        return;
    }
    if (sample_now >= m_next_catalog)
    {
        (void)m_catalog.step(runtime);
        m_next_catalog = sample_now + std::chrono::milliseconds(25);
    }
    if (!m_catalog.pass_completed())
        return;

    const auto now = clock::now();
    if (native == ui_session::screen::loading)
    {
        publish_input_hold(true);
        m_buy_open_at.store(0, std::memory_order_release);
        m_memory = {};
        m_in_game = false;
        m_lobby_attempts = {};
        return;
    }
    if (now < m_next_observe)
        return;
    m_next_observe = now + std::chrono::milliseconds(
        rejoining || now - m_last_action < std::chrono::seconds(3) ? 80 : 250);
    const auto seen = observe(runtime, now, native);
    if (m_top_popup != m_reported_modal)
    {
        m_reported_modal = m_top_popup;
        if (rejoining && !seen.in_game && seen.popup && !seen.dismissible && !seen.accept_visible)
            diagnostics::emit(diagnostics::event::matchflow_missing, diagnostics::severity::warning,
                              diagnostics::code_domain::mode, 200u);
    }
    const bool team_menu_pending = match_logic::team_menu_blocks_input(seen, m_memory);
    if (render::menu_open() || (!m_escape_held && (::GetAsyncKeyState(VK_ESCAPE) & 0x8000)))
        m_memory.team_pause_requested = false;

    publish_input_hold(team_menu_pending || ui_session::blocks_gameplay(observed_screen(), seen.cursor_free, seen.popup,
                                                                          false, seen.match_ended));

    if (const auto request = m_spawn_buy.load(std::memory_order_acquire);
        request && cfg.enabled && cfg.auto_buy && !spawn_purchase_clicked(request))
    {
        if (!render::menu_open() && native == ui_session::screen::gameplay && buy_panel_open() &&
            !seen.popup && !team_menu_pending && !seen.match_ended)
        {
            const auto local = game::local_player().snapshot();
            const auto window = ::FindWindowW(nullptr, L"Counter-Strike 2");
            if (local && local->alive && local->team == static_cast<int>((request >> 16) & 0xff) &&
                window && game::panorama::active_root_window() == window)
                if (const auto button = visible_buy_button(runtime, static_cast<std::uint16_t>(request));
                    button && start_click(runtime, button, window))
                    m_click.spawn_buy = request;
        }
        return;
    }

    if (!acting || (now < m_next_action && !team_menu_pending) || render::menu_open() ||
        game::input_bindings().text_entry_active())
        return;
    const auto window = ::FindWindowW(nullptr, L"Counter-Strike 2");
    if (!window || game::panorama::active_root_window() != window)
        return;

    match_logic::settings rules{};
    rules.rejoin = cfg.auto_rejoin;
    rules.disconnect = cfg.auto_disconnect;
    rules.mode = static_cast<match_logic::game_mode>(std::clamp(cfg.game_mode, 0, 4));
    rules.score_limit = cfg.disconnect_score;
    rules.seconds_limit = m_seconds_limit;
    rules.team = cfg.team == 0 ? 2 : cfg.team == 1 ? 3 : 0;
    const auto next = match_logic::decide(seen, rules, m_memory);
    if (!seen.in_game)
    {
        const auto candidate = [&] {
            switch (next)
            {
                case action::open_play: return m_play_target;
                case action::open_matchmaking: return m_official_target;
                case action::pick_mode: return m_mode_target;
                case action::start_search: return m_start_target;
                case action::accept_match: return m_popup_accept;
                case action::dismiss_popup: return m_popup_close;
                default: return std::uintptr_t{};
            }
        }();
        if (!m_lobby_attempts.allow(next, candidate)) return;
    }
    if (next == action::none)
        return;
    const bool done = perform(next, seen, rules, runtime, window);
    if (done && m_click.step == click::phase::moved)
    {
        m_click.pending = next;
        if (!seen.in_game) m_lobby_attempts.sent();
    }
    if (!done || m_click.step == click::phase::idle)
        diagnostics::emit(done ? diagnostics::event::matchflow_action : diagnostics::event::matchflow_missing,
                          done ? diagnostics::severity::information : diagnostics::severity::warning,
                          diagnostics::code_domain::mode, static_cast<std::uint32_t>(next));
    if (!done)
    {
        if (next == action::open_team_pause) m_memory.team_pause_requested = false;
        if (next == action::open_team_selector || next == action::close_team_pause)
            m_memory.team_menu_requested = false;
        if (next == action::pick_team && m_memory.team_attempts) --m_memory.team_attempts;
        if (next == action::exit_to_menu) m_memory.exit_pressed = false;
    }
    if (done)
        m_last_action = now;
    else if (next == action::open_pause_menu)
        m_memory.leave_pause_requested = false;
    m_next_action = now + (next == action::start_search ? std::chrono::milliseconds(1800) :
                           next == action::pick_team ? std::chrono::milliseconds(950) :
                           std::chrono::milliseconds(450));
}
}
