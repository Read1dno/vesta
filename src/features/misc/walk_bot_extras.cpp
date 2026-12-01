#include <stdafx.hpp>
#include <features/misc/walk_bot_detail.hpp>
#include <features/misc/match_flow.hpp>
#include <features/misc/match_flow_logic.hpp>
#include <config/misc.hpp>
#include <config/settings.hpp>
#include <diagnostics/journal.hpp>
#include <features/aimbot/aimbot.hpp>
#include <foundation/identity.hpp>
#include <game/memory/bound_services.hpp>
#include <game/state/constants.hpp>
#include <game/state/level.hpp>
#include <game/state/services.hpp>
#include <platform/windows/input.hpp>
#include <platform/windows/storage.hpp>
#include <simulation/collision.hpp>
#include <render/presentation.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>

namespace features::misc
{
using namespace walk_detail;

namespace
{
constexpr float k_reload_seconds = 2.6f;
constexpr float k_eye = 64.0f;

[[nodiscard]] std::filesystem::path recordings_folder(const std::string& map, const int team)
{
    return platform::windows::runtime_storage::paths().root / L"walkbot" / std::filesystem::u8path(map) /
           (team == 3 ? L"ct" : L"t");
}

[[nodiscard]] std::string current_map()
{
    const auto level = game::level().name();
    if (!level || level->empty())
        return {};
    auto map = *level;
    if (const auto slash = map.find_last_of("/\\"); slash != std::string::npos)
        map = map.substr(slash + 1);
    if (const auto dot = map.find_last_of('.'); dot != std::string::npos)
        map.resize(dot);
    return map;
}
}

void walk_bot_t::note_idle(const std::uint32_t reason)
{
    const auto changed = reason != m_idle_reason;
    m_idle_reason = reason;
    if (changed || m_idle_note.allow())
        diagnostics::emit(diagnostics::event::walkbot_idle, diagnostics::severity::information,
                          diagnostics::code_domain::mode, reason);
}

namespace
{
using walk_settings = config::general_profile::walk_bot;

[[nodiscard]] std::optional<std::vector<buy_logic::slot>> read_buy_loadout(std::uintptr_t controller,
                                                                            std::uint32_t* failure = nullptr,
                                                                            std::vector<buy_logic::slot>* rows = nullptr)
{
    if (failure)
        *failure = 0;
    const auto& process = game::bound_memory().process;
    const auto inventory_offset = SCHEMA("CCSPlayerController", "m_pInventoryServices"_id);
    if (inventory_offset <= 0 || !controller)
    {
        if (failure)
            *failure = 8;
        return std::nullopt;
    }
    const auto inventory = process.load<std::uintptr_t>(controller + inventory_offset);
    if (!inventory)
    {
        if (failure)
            *failure = 9;
        return std::nullopt;
    }
    return buy_logic::read(inventory,
        {static_cast<std::uint32_t>(SCHEMA("CCSPlayerController_InventoryServices", "m_vecServerAuthoritativeWeaponSlots"_id)),
         static_cast<std::uint32_t>(SCHEMA("ServerAuthoritativeWeaponSlot_t", "unClass"_id)),
         static_cast<std::uint32_t>(SCHEMA("ServerAuthoritativeWeaponSlot_t", "unSlot"_id)),
         static_cast<std::uint32_t>(SCHEMA("ServerAuthoritativeWeaponSlot_t", "unItemDefIdx"_id))},
        [&process](auto address, auto* destination, auto size){ return process.copy(address,destination,size); },
        failure, rows);
 }

[[nodiscard]] int buy_mode_now(const walk_settings& cfg)
{
    const auto game_type = game::variables().get<std::int32_t>(CONVAR("game_type"_id));
    const auto game_mode = game::variables().get<std::int32_t>(CONVAR("game_mode"_id));
    if (game_type == 1 && game_mode == 2)
        return walk_settings::buy_deathmatch;
    if (game_type == 0 && game_mode == 0)
        return walk_settings::buy_casual;
    if (game_type == 0 && game_mode == 2)
        return walk_settings::buy_wingman;
    if (game_type == 0 && game_mode == 1)
        return cfg.game_mode == static_cast<int>(match_logic::game_mode::premier) ? walk_settings::buy_premier
                                                                                  : walk_settings::buy_competitive;
    return walk_settings::buy_default;
}

[[nodiscard]] const walk_settings::buy_preset& buy_preset_for(const walk_settings& cfg, const int mode)
{
    const auto& own = cfg.buy_presets[static_cast<std::size_t>(mode)];
    return mode != walk_settings::buy_default && own.custom ? own : cfg.buy_presets[walk_settings::buy_default];
}
}

void walk_bot_t::cancel_dm_buy()
{
    if (m_dm_request) match_flow().request_spawn_purchase(0);
    m_dm_request = 0;
    m_dm_definition = m_dm_menu_key = 0;
    m_dm_reported_confirmation = false;
    m_dm_phase = walk_logic::dm_buy_phase::done;
}

void walk_bot_t::arm_dm_buy(const clock::time_point now, const bool after_match_reset)
{
    cancel_dm_buy();
    release_keys();
    m_dm_after_match_reset = after_match_reset;
    ++m_dm_epoch;
    m_dm_armed_at = m_dm_phase_at = now;
    m_dm_phase = walk_logic::dm_buy_phase::settle;
}

bool walk_bot_t::dm_auto_buy(const player_state& player, const clock::time_point now, bool focused)
{
    using enum walk_logic::dm_buy_phase;
    using action = walk_logic::dm_buy_action;
    using ms = std::chrono::milliseconds;
    const auto snapshot = config::get_runtime_snapshot();
    const auto& cfg = snapshot->general.m_walk_bot;
    if (!cfg.auto_buy || buy_mode_now(cfg) != walk_settings::buy_deathmatch)
    {
        m_dm_reset_watch = {};
        if (m_dm_phase != settle) cancel_dm_buy();
        return false;
    }
    const auto state = read_game_rules();
    const auto event = m_dm_reset_watch.sample(
        state.warmup_known ? std::optional{state.warmup} : std::nullopt,
        state.round_start_known ? std::optional{state.round_start} : std::nullopt,
        player.immune && !player.moved, player.active_pistol && !player.has_main_weapon, m_dm_phase == done);
    if (event != walk_logic::dm_reset_event::none)
    {
        arm_dm_buy(now, event == walk_logic::dm_reset_event::match_started);
        diagnostics::emit(diagnostics::event::walkbot_buy, diagnostics::severity::information,
                          diagnostics::code_domain::mode, m_dm_after_match_reset ? 325u : 326u);
    }
    if (m_dm_phase == done) return false;
    const auto& gateway = platform::windows::bound_input();
    const auto user_moving = [&] {
        for (const auto* control : {&m_forward, &m_back, &m_left, &m_right, &m_duck, &m_jump})
            if (!control->pressed && control->binding.device == game::input_device::keyboard &&
                control->binding.virtual_key && gateway.physical_key_down(control->binding.virtual_key))
                return true;
        return false;
    };
    const auto screen = match_flow().observed_screen();
    const bool authorized = focused && !match_flow().holds_input() && !user_moving() &&
                            (screen == ui_session::screen::gameplay || screen == ui_session::screen::unknown);

    if (m_dm_phase == settle && !m_dm_definition)
    {
        const auto& preset = buy_preset_for(cfg, walk_settings::buy_deathmatch);
        std::array<walk_logic::buy_entry, walk_settings::k_buy_items> entries{};
        const auto used = static_cast<std::size_t>(std::clamp(preset.count, 0, walk_settings::k_buy_items));
        for (std::size_t i = 0; i < used; ++i)
        {
            const auto& entry = preset.items[i];
            if (entry.weapon <= 0 || entry.weapon >= walk_settings::k_buy_weapon_count) continue;
            entries[i] = {entry.enabled, buy_logic::weapons[entry.weapon].definition, entry.side,
                          entry.money_rule, entry.money};
        }
        const auto item = walk_logic::dm_spawn_item(std::span{entries.data(), used}, player.team, preset.random_one,
                                                     std::uniform_real_distribution<float>(0.f, 1.f)(m_random));
        if (item) m_dm_definition = item->definition;
        const auto key = snapshot->general.m_game_controls.buy_menu;
        if (key > 0 && key < 256) m_dm_menu_key = static_cast<std::uint16_t>(key);
    }

    const walk_logic::dm_buy_observation seen{
        .life_age = std::chrono::duration_cast<ms>(now - m_dm_armed_at),
        .phase_age = std::chrono::duration_cast<ms>(now - m_dm_phase_at),
        .configured = m_dm_definition != 0 && m_dm_menu_key != 0,
        .authorized = authorized,
        .immune = player.immune, .moved = player.moved, .main_weapon = player.has_main_weapon,
        .closed_and_captured = ui_session::buy_can_open(player.buy_menu_open, player.cursor_captured),
        .menu_open = player.buy_menu_open, .clicked = match_flow().spawn_purchase_clicked(m_dm_request),
        .acquired = player.has_dm_selection, .after_match_reset = m_dm_after_match_reset,
        .pistol_only = player.active_pistol && !player.has_main_weapon,
    };
    const auto next = walk_logic::next_dm_buy(m_dm_phase, seen);
    const auto report = [](std::uint32_t code, bool success = false) {
        diagnostics::emit(diagnostics::event::walkbot_buy,
                          success ? diagnostics::severity::information : diagnostics::severity::warning,
                          diagnostics::code_domain::mode, code);
    };
    const auto phase = [&](walk_logic::dm_buy_phase v) { m_dm_phase = v; m_dm_phase_at = now; };
    if (m_dm_phase == verifying && !m_dm_reported_confirmation && (next == action::close || next == action::release))
    {
        report(seen.acquired ? 323u : 324u, seen.acquired);
        m_dm_reported_confirmation = true;
    }
    switch (next)
    {
        case action::release:
            if (m_dm_phase == opening && authorized) report(321u);
            cancel_dm_buy();
            return false;
        case action::hold:
            return true;
        case action::open:
            release_keys();
            if (m_tapped_key || gateway.physical_key_down(m_dm_menu_key) ||
                m_forward.pressed || m_back.pressed || m_left.pressed || m_right.pressed ||
                m_duck.pressed || m_jump.pressed)
                return true;
            tap_key(m_dm_menu_key);
            if (m_tapped_key == m_dm_menu_key)
            {
                phase(opening);
                report(320u, true);
            }
            return true;
        case action::target:
            m_dm_request = (m_dm_epoch << 24) | (static_cast<std::uint64_t>(player.team) << 16) | m_dm_definition;
            match_flow().request_spawn_purchase(m_dm_request);
            phase(targeting);
            return true;
        case action::verify:
            match_flow().request_spawn_purchase(0);
            phase(verifying);
            return true;
        case action::close:

            match_flow().request_spawn_purchase(0);
            if (m_tapped_key || gateway.physical_key_down(m_dm_menu_key))
            {
                if (seen.life_age < ms{3000}) return true;
                cancel_dm_buy();
                return false;
            }
            if (m_dm_phase == targeting) report(322u);
            tap_key(m_dm_menu_key);
            phase(closing);
            return true;
    }
    return false;
}

void walk_bot_t::auto_buy(const player_state& player, const clock::time_point now)
{
    const auto snapshot = config::get_runtime_snapshot();
    const auto& cfg = snapshot->general.m_walk_bot;
    const auto mode = buy_mode_now(cfg);
    if (!cfg.auto_buy || mode == walk_settings::buy_deathmatch)
    {
        m_buy_queue.clear();
        m_buy_waiting_menu = false;
        return;
    }
    if (render::menu_open() || match_flow().holds_input())
    {
        if (!m_buy_queue.empty()) release_tapped_key(true);
        m_buy_queue.clear();
        m_buy_waiting_menu = false;
        return;
    }
    if (!m_buy_queue.empty())
    {
        if (walk_logic::buy_attempt_expired(m_buy_started_at, now) || player.team != m_buy_team)
        {
            m_buy_queue.clear();
            m_buy_waiting_menu = false;
            release_tapped_key(true);
            note_idle(12);
            return;
        }
        if (!player.in_buy_zone)
        {
            m_buy_queue.clear();
            m_buy_waiting_menu = false;
            release_tapped_key(true);
            return;
        }
        if (m_buy_waiting_menu)
        {
            if (player.buy_menu_open)
            {
                m_buy_waiting_menu = false;
                m_next_buy_key = now + std::chrono::milliseconds(std::uniform_int_distribution<int>(
                                           180, 280)(m_random));
            }
            else if (now - m_buy_first_key < std::chrono::milliseconds(1000))
                return;
            else
            {
                if (m_buy_note.allow())
                    diagnostics::emit(diagnostics::event::walkbot_buy, diagnostics::severity::warning,
                                      diagnostics::code_domain::mode, 200u);
                m_buy_queue.clear();
                m_buy_waiting_menu = false;
                return;
            }
        }
        if (now < m_next_buy_key || m_tapped_key)
            return;
        const bool first = m_buy_first_key == clock::time_point{};

        if (first ? !ui_session::buy_can_open(player.buy_menu_open, player.cursor_captured) : !player.buy_menu_open)
        {
            m_buy_queue.clear();
            return;
        }
        if (m_buy_keys_sent > 0 && m_buy_queue.size() > 1)
        {
            const auto index = (m_buy_keys_sent - 1) / 2;
            if (index >= m_buy_selected.size() ||
                !walk_logic::buy_entry_applies(m_buy_selected[index], player.team, player.money))
            {
                m_buy_queue.clear();
                if (player.buy_menu_open)
                    tap_key(static_cast<std::uint16_t>(snapshot->general.m_game_controls.buy_menu));
                return;
            }
        }
        if (m_buy_keys_sent > 0 && m_buy_queue.size() > 1)
        {
            const auto index = (m_buy_keys_sent - 1) / 2;
            std::uint32_t failure{};
            const auto fresh = read_buy_loadout(player.controller, &failure);
            const auto expected = buy_logic::resolve(m_buy_loadout, player.team, m_buy_selected[index].definition);
            const auto actual = fresh ? buy_logic::resolve(*fresh, player.team, m_buy_selected[index].definition)
                                      : std::nullopt;
            if (!actual || !expected || *actual != *expected)
            {
                if (m_buy_note.allow())
                    diagnostics::emit(diagnostics::event::walkbot_buy, diagnostics::severity::warning,
                                      diagnostics::code_domain::mode, failure ? failure : 100u);
                m_buy_queue.clear();
                if (player.buy_menu_open)
                    tap_key(static_cast<std::uint16_t>(snapshot->general.m_game_controls.buy_menu));
                note_idle(10);
                return;
            }
        }
        tap_key(m_buy_queue.front());
        if (!m_tapped_key)
            return;
        if (first) ++m_buy_open_attempts;

        if (ui_session::item_digit(m_buy_keys_sent, m_buy_queue.size()))
        {
            m_bought_round = m_buy_attempt_round;
            m_bought_life_round = m_life;
        }
        ++m_buy_keys_sent;
        m_buy_queue.erase(m_buy_queue.begin());
        if (first)
        {
            m_buy_first_key = now;
            m_buy_waiting_menu = !player.buy_menu_open;
        }
        m_next_buy_key = now + std::chrono::milliseconds(std::uniform_int_distribution<int>(
                                   140, 240)(m_random));
        return;
    }
    if (!ui_session::buy_can_open(player.buy_menu_open, player.cursor_captured))
        return;
    const auto round_rules = read_game_rules();

    const auto round_id = round_rules.valid ? round_rules.rounds :
                           m_buy_attempt_life == m_life ? m_buy_attempt_round : -1;
    if (m_buy_attempt_life == m_life && m_buy_attempt_round == -1 && round_id >= 0)
    {
        m_buy_attempt_round = round_id;
        if (m_bought_life_round == m_life) m_bought_round = round_id;
    }
    if (m_buy_attempt_life != m_life || m_buy_attempt_round != round_id)
    {
        m_buy_attempt_life = m_life;
        m_buy_attempt_round = round_id;
        m_buy_open_attempts = 0;
    }
    if (m_buy_open_attempts >= 2) return;
    if (m_bought_round == round_id && m_bought_life_round == m_life)
        return;
    if (!player.in_buy_zone || now - m_spawned_at < std::chrono::milliseconds(500))
        return;
    if (player.money < 0 || now < m_next_buy_key)
        return;
    m_next_buy_key = now + std::chrono::milliseconds(250);
    std::uint32_t failure{};
    std::vector<buy_logic::slot> rows;
    const auto loadout = read_buy_loadout(player.controller, &failure, &rows);
    if (!loadout)
    {
        if (m_buy_note.allow())
            diagnostics::emit(diagnostics::event::walkbot_buy, diagnostics::severity::warning,
                              diagnostics::code_domain::mode, failure);
        note_idle(10);
        return;
    }
    if (game::variables().get<bool>(CONVAR("cl_buywheel_nonumberpurchasing"_id)))
    {
        note_idle(11);
        return;
    }

    const auto& preset = buy_preset_for(cfg, mode);
    std::array<walk_logic::buy_entry, walk_settings::k_buy_items> entries{};
    const auto used = static_cast<std::size_t>(std::clamp(preset.count, 0, walk_settings::k_buy_items));
    if (!used)
    {

        if (m_buy_note.allow())
            diagnostics::emit(diagnostics::event::walkbot_buy, diagnostics::severity::warning,
                              diagnostics::code_domain::mode, 300u);
        return;
    }
    for (std::size_t i = 0; i < used; ++i)
    {
        const auto& item = preset.items[i];
        if (item.weapon < 0 || item.weapon >= walk_settings::k_buy_weapon_count) continue;
        const auto index = static_cast<std::size_t>(item.weapon);
        entries[i] = {item.enabled, buy_logic::weapons[index].definition, item.side, item.money_rule, item.money};
    }
    m_buy_queue = walk_logic::buy_keys(
        std::span{entries.data(), used}, player.team, player.money, preset.random_one,
        std::uniform_real_distribution<float>(0.0f, 1.0f)(m_random),
        static_cast<std::uint16_t>(std::clamp(snapshot->general.m_game_controls.buy_menu, 1, 255)), *loadout, &m_buy_selected);
    m_buy_keys_sent = 0;
    m_buy_started_at = now;
    m_buy_team = player.team;
    m_buy_loadout = *loadout;
    if (m_buy_queue.empty() && m_buy_note.allow())
    {
        std::size_t applicable{};
        std::size_t resolvable{};
        for (std::size_t i = 0; i < used; ++i)
            if (walk_logic::buy_entry_applies(entries[i], player.team, player.money))
            {
                ++applicable;
                if (buy_logic::resolve(*loadout, player.team, entries[i].definition))
                    ++resolvable;
            }
        const auto reason = !applicable ? 302u : !resolvable ? 303u : 301u;
        diagnostics::emit(diagnostics::event::walkbot_buy, diagnostics::severity::warning,
                          diagnostics::code_domain::mode, reason);
        if (reason == 303u)
            for (std::size_t i = 0; i < used; ++i)
                if (walk_logic::buy_entry_applies(entries[i], player.team, player.money) &&
                    !buy_logic::resolve(*loadout, player.team, entries[i].definition))
                {
                    diagnostics::emit(diagnostics::event::walkbot_buy, diagnostics::severity::warning,
                                      diagnostics::code_domain::mode, 1000u + entries[i].definition);
                    for (const auto& row : rows)
                        if (row.team == player.team && row.definition == entries[i].definition)
                            diagnostics::emit(diagnostics::event::walkbot_buy, diagnostics::severity::warning,
                                              diagnostics::code_domain::mode, 2000u + row.position);
                }
    }
    m_buy_waiting_menu = false;
    m_buy_first_key = {};
    m_next_buy_key = now + std::chrono::milliseconds(std::uniform_int_distribution<int>(
                               200, 450)(m_random));
}

void walk_bot_t::auto_reload(const player_state& player, const path* route, const clock::time_point now)
{
    const auto snapshot = config::get_runtime_snapshot();
    if (!snapshot->general.m_walk_bot.auto_reload || now < m_next_reload_check || now < m_reload_cooldown)
        return;
    m_next_reload_check = now + std::chrono::milliseconds(200);
    if (!game::rules::is_firearm(game::local_player().weapon_type()))
        return;
    const auto weapon = game::local_player().weapon();
    const auto data = game::local_player().weapon_vdata();
    if (!weapon || !data)
        return;
    const auto& process = game::bound_memory().process;
    const auto clip = process.load<std::int32_t>(weapon + SCHEMA("C_BasePlayerWeapon", "m_iClip1"_id));
    const auto max_clip = process.load<std::int32_t>(data + SCHEMA("CBasePlayerWeaponVData", "m_iMaxClip1"_id));
    if (!walk_logic::wants_reload(clip, max_clip))
        return;
    if (recent(features::aimbot::aim().view_engaged_ticks(), now, std::chrono::milliseconds(600)))
        return;

    std::vector<walk_logic::threat> threats;
    if (const auto players = game::world().players())
        for (const auto& other : *players)
            if (other.health > 0 && other.pawn != player.pawn && game::local_player().is_enemy(other.team))
                threats.push_back({other.origin + foundation::vec3{0.0f, 0.0f, k_eye}, other.velocity});
    const auto& world = simulation::collision();
    const auto progress = m_progress.load(std::memory_order_acquire);
    const auto speed = std::max(flat(player.velocity).length(), 0.0f);
    const auto own_eye = [&](const float t)
    {
        if (!route || route->empty())
            return player.eye;
        return point_at(*route, progress + speed * t) + foundation::vec3{0.0f, 0.0f, k_eye};
    };
    const auto visible = [&](const foundation::vec3& a, const foundation::vec3& b)
    {
        if (!world.valid())
            return a.distance(b) < 1500.0f;
        return !world.trace_ray(a, b).hit;
    };
    if (!walk_logic::reload_window_safe(own_eye, threats, k_reload_seconds + 0.4f, visible))
        return;
    tap_key(static_cast<std::uint16_t>(std::clamp(snapshot->general.m_game_controls.reload, 1, 255)));
    m_reload_cooldown = now + std::chrono::milliseconds(3500);
    diagnostics::emit(diagnostics::event::walkbot_obstacle, diagnostics::severity::information,
                      diagnostics::code_domain::mode, 30u);
}

void walk_bot_t::load_recordings(const std::string& map, const int team)
{
    m_recordings_map = map;
    m_recordings_team = team;
    m_recordings.clear();
    std::error_code error;
    const auto folder = recordings_folder(map, team);
    auto iterator = std::filesystem::directory_iterator(folder, error);
    for (std::filesystem::directory_iterator end; !error && iterator != end; iterator.increment(error))
    {
        const auto& entry = *iterator;
        if (m_recordings.size() >= 64)
            break;
        if (!entry.is_regular_file(error) || entry.path().extension() != L".route")
            continue;
        const auto size = entry.file_size(error);
        if (error || size == 0 || size > 16u * 1024u * 1024u)
            continue;
        std::ifstream in(entry.path(), std::ios::binary);
        std::string text(static_cast<std::size_t>(size), '\0');
        if (!in.read(text.data(), static_cast<std::streamsize>(text.size())))
            continue;
        if (auto parsed = walk_logic::parse_recording(text); parsed && parsed->map == map && parsed->team == team)
            m_recordings.push_back(std::move(*parsed));
    }
    auto shown = std::make_shared<const std::vector<walk_logic::recording>>(m_recordings);
    std::scoped_lock lock(m_route_mutex);
    m_recordings_shown = std::move(shown);
}

void walk_bot_t::record(const player_state& player, const clock::time_point now)
{
    const auto snapshot = config::get_runtime_snapshot();
    const auto& cfg = snapshot->general.m_walk_bot;
    const auto& gateway = platform::windows::bound_input();
    const bool key = focus_ready() && cfg.record_key > 0 && cfg.record_key < 256 &&
                     gateway.physical_key_down(static_cast<std::uint16_t>(cfg.record_key));
    const bool pressed = key && !m_record_key_was_down;
    m_record_key_was_down = key;
    static_cast<void>(now);

    if (pressed && !m_recording_active)
    {
        m_recording = {current_map(), player.team, {}};
        std::scoped_lock lock(m_route_mutex);
        m_recording_active = !m_recording.map.empty();
        return;
    }
    if (pressed && m_recording_active)
    {
        {
            std::scoped_lock lock(m_route_mutex);
            m_recording_active = false;
        }
        if (m_recording.points.size() >= 2)
        {
            std::error_code error;
            const auto folder = recordings_folder(m_recording.map, m_recording.team);
            std::filesystem::create_directories(folder, error);
            const auto stamp = std::chrono::system_clock::now().time_since_epoch().count();
            std::ofstream out(folder / (std::to_string(stamp) + ".route"), std::ios::binary | std::ios::trunc);
            out << walk_logic::serialize(m_recording);
            diagnostics::emit(diagnostics::event::walkbot_route, diagnostics::severity::information,
                              diagnostics::code_domain::worker, static_cast<std::uint32_t>(m_recording.points.size()));
            load_recordings(m_recording.map, m_recording.team);
        }
        return;
    }
    if (!m_recording_active)
        return;

    const auto held = [&](const game::input_action which)
    {
        const auto binding = game::input_bindings().resolve(which);
        return binding.device == game::input_device::keyboard && binding.virtual_key &&
               gateway.physical_key_down(binding.virtual_key);
    };
    walk_logic::recorded_point next{player.origin, 0};
    if (held(game::input_action::jump) || (!player.on_ground && player.velocity.z > 120.0f))
        next.flags |= walk_logic::recorded_point::jump;
    if (held(game::input_action::duck))
        next.flags |= walk_logic::recorded_point::duck;
    const auto use_key = snapshot->general.m_game_controls.use;
    if (use_key > 0 && use_key < 256 && gateway.physical_key_down(static_cast<std::uint16_t>(use_key)))
        next.flags |= walk_logic::recorded_point::use;
    if (m_recording.points.empty() || walk_logic::should_record(m_recording.points.back(), next))
        m_recording.points.push_back(next);
}
}
