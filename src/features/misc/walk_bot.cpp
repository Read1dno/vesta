#include <stdafx.hpp>
#include <features/misc/walk_bot_detail.hpp>
#include <features/aimbot/aimbot.hpp>
#include <features/misc/auto_stop.hpp>
#include <features/misc/match_flow.hpp>
#include <features/misc/misc.hpp>
#include <config/misc.hpp>
#include <config/settings.hpp>
#include <foundation/identity.hpp>
#include <game/memory/bound_services.hpp>
#include <game/state/level.hpp>
#include <game/state/runtime.hpp>
#include <game/state/services.hpp>
#include <platform/windows/input.hpp>

#include <algorithm>

namespace features::misc
{
using namespace walk_detail;

walk_bot_t& walk_bot()
{
    static walk_bot_t value{};
    return value;
}

bool walk_bot_t::same_level(const player_state& player, const foundation::vec3& point)
{
    return same_level_impl(player.on_ground || player.on_ladder, player.origin, point);
}

bool walk_bot_t::read_player(player_state& out) const
{
    const auto local = game::local_player().snapshot();
    if (!local || !local->pawn || !local->alive || (local->team != 2 && local->team != 3))
        return false;
    const auto pawn = local->pawn;
    const auto& process = game::bound_memory().process;
    const auto field = [&](const std::int32_t offset, auto& value) {
        return offset > 0 && process.copy(pawn + offset, &value, sizeof(value));
    };
    const auto finite = [](const foundation::vec3& vec) {
        return std::isfinite(vec.x) && std::isfinite(vec.y) && std::isfinite(vec.z);
    };
    std::uintptr_t node{};
    std::uint32_t flags{};
    std::uint8_t move_type{};
    const auto origin = SCHEMA("CGameSceneNode", "m_vecAbsOrigin"_id);
    out.spatial_ready = field(SCHEMA("C_BaseEntity", "m_pGameSceneNode"_id), node) && node && origin > 0 &&
                        process.copy(node + origin, &out.origin, sizeof(out.origin)) && finite(out.origin);
    (void)field(SCHEMA("C_BaseEntity", "m_vecAbsVelocity"_id), out.velocity);
    if (!finite(out.velocity)) out.velocity = {};
    (void)field(SCHEMA("C_BaseEntity", "m_fFlags"_id), flags);
    (void)field(SCHEMA("C_BaseEntity", "m_MoveType"_id), move_type);
    out.view_ready = out.spatial_ready && game::camera().sample(out.eye, out.view);
    if (out.spatial_ready && !out.view_ready)
    {
        if (field(SCHEMA("C_CSPlayerPawn", "m_angEyeAngles"_id), out.view) && finite(out.view))
        {
            out.eye = out.origin + foundation::vec3{0.0f,0.0f,(flags & 2u) ? 46.0f : 64.0f};
            out.view_ready = true;
        }
    }
    out.pawn = pawn;
    out.controller = local->controller;
    out.team = local->team;
    out.active_pistol = local->weapon && local->weapon_vdata && local->weapon_type == 1;
    out.on_ground = (flags & 1u) != 0u;
    out.on_ladder = move_type == k_movetype_ladder;
    (void)field(SCHEMA("C_CSPlayerPawn", "m_bInBuyZone"_id), out.in_buy_zone);
    std::uint8_t open{};
    const bool pawn_says_open = field(SCHEMA("C_CSPlayerPawn", "m_bIsBuyMenuOpen"_id), open) && open == 1;
    CURSORINFO cursor{sizeof(CURSORINFO)};
    const bool cursor_known = ::GetCursorInfo(&cursor) != FALSE;
    RECT clip{};
    const bool clipped = ::GetClipCursor(&clip) && clip.right - clip.left <= 4 && clip.bottom - clip.top <= 4;
    out.cursor_captured = ui_session::captured_cursor(cursor_known, (cursor.flags & CURSOR_SHOWING) != 0, clipped);
    out.buy_menu_open = !out.cursor_captured && (pawn_says_open || match_flow().buy_panel_open());
    const auto pawn_flag = [&](const std::int32_t offset) { return offset > 0 && process.load<bool>(pawn + offset); };
    out.immune = pawn_flag(SCHEMA("C_CSPlayerPawn", "m_bGunGameImmunity"_id));
    out.moved = pawn_flag(SCHEMA("C_CSPlayerPawnBase", "m_bHasMovedSinceSpawn"_id));
    if (const auto spawn_offset = SCHEMA("C_CSPlayerPawnBase", "m_flLastSpawnTimeIndex"_id); spawn_offset > 0)
        out.spawn_time = process.load<float>(pawn + spawn_offset);
    if (const auto services = process.load<std::uintptr_t>(pawn + SCHEMA("C_BasePlayerPawn", "m_pWeaponServices"_id)))
    {
        const auto list = services + SCHEMA("CPlayer_WeaponServices", "m_hMyWeapons"_id);
        const auto count = std::clamp(process.load<std::int32_t>(list), 0, 16);
        const auto handles = process.load<std::uintptr_t>(list + 8);
        std::array<std::uint32_t, 16> held{};
        if (count > 0 && handles && process.copy(handles, held.data(), static_cast<std::size_t>(count) * 4))
            for (int i = 0; i < count && (!out.has_main_weapon || (m_dm_definition && !out.has_dm_selection)); ++i)
                if (const auto weapon = game::entity_index().lookup(held[static_cast<std::size_t>(i)]))
                {
                    if (m_dm_definition && !out.has_dm_selection)
                    {
                        const auto attr = SCHEMA("C_EconEntity", "m_AttributeManager"_id);
                        const auto item = SCHEMA("C_AttributeContainer", "m_Item"_id);
                        const auto def = SCHEMA("C_EconItemView", "m_iItemDefinitionIndex"_id);
                        out.has_dm_selection = attr > 0 && item > 0 && def > 0 &&
                            process.load<std::uint16_t>(weapon + attr + item + def) == m_dm_definition;
                    }
                    if (!out.has_main_weapon)
                        if (const auto vdata =
                                process.load<std::uintptr_t>(weapon + SCHEMA("C_BaseEntity", "m_nSubclassID"_id) + 0x8))
                            out.has_main_weapon = walk_logic::main_weapon_type(
                                process.load<std::uint32_t>(vdata + SCHEMA("CCSWeaponBaseVData", "m_WeaponType"_id)));
                }
    }
    if (const auto services_offset = SCHEMA("CCSPlayerController", "m_pInGameMoneyServices"_id);
        services_offset > 0 && out.controller)
        if (const auto services = process.load<std::uintptr_t>(out.controller + services_offset))
            out.money = process.load<std::int32_t>(services +
                                                   SCHEMA("CCSPlayerController_InGameMoneyServices", "m_iAccount"_id), -1);
    return true;
}

bool walk_bot_t::game_ui_open(const player_state& player) const
{
    CURSORINFO cursor{};
    cursor.cbSize = sizeof(cursor);
    if (!player.cursor_captured && ::GetCursorInfo(&cursor) && (cursor.flags & CURSOR_SHOWING) != 0 && cursor.hCursor != nullptr)
        return true;
    return player.buy_menu_open || match_flow().holds_input();
}

void walk_bot_t::tick()
{
    const auto snapshot = config::get_runtime_snapshot();
    struct autofire_guard
    {
        bool active{};
        ~autofire_guard() { features::aimbot::g_walk_autofire.store(active, std::memory_order_release); }
    } autofire;
    if (!snapshot)
    {
        cancel_dm_buy();
        stop_walking();
        return;
    }
    const auto& cfg = snapshot->general.m_walk_bot;
    release_tapped_key(!cfg.enabled);
    if (!cfg.enabled)
    {
        cancel_dm_buy();
        m_dm_reset_watch = {};
        m_buy_queue.clear();
        m_buy_waiting_menu = false;
        features::aimbot::g_walk_autofire.store(false, std::memory_order_release);
        stop_walking();
        std::scoped_lock lock(m_route_mutex);
        m_recording_active = false;
        return;
    }

    const auto graph = simulation::nav_mesh().current();
    if (graph != m_graph)
    {
        stop_walking();
        m_banned.clear();
        m_recent.clear();
        m_unreachable.clear();
        std::scoped_lock lock(m_route_mutex);
        m_graph = graph;
    }
    bind_controls();
    {
        std::scoped_lock lock(m_route_mutex);
        m_walking = true;
    }

    const auto now = clock::now();
    player_state player{};
    if (!read_player(player))
    {
        cancel_dm_buy();
        m_dm_reset_watch.window_open = false;
        m_dm_reset_watch.had_sample = false;
        const auto screen = match_flow().observed_screen();
        if (screen == ui_session::screen::lobby || screen == ui_session::screen::loading) m_dm_reset_watch = {};
        if (m_was_alive)
            reset_route();
        m_was_alive = false;
        m_previous_origin_valid = false;
        m_buy_queue.clear();
        m_buy_waiting_menu = false;
        release_tapped_key(true);
        note_idle(3);
        release_keys();
        return;
    }
    const bool teleported = player.spatial_ready && m_previous_origin_valid &&
                            player.origin.distance(m_previous_origin) > 200.0f;
    const bool respawned = player.spawn_time != m_spawn_time;
    m_spawn_time = player.spawn_time;
    if (player.pawn != m_pawn || !m_was_alive || teleported || respawned)
    {
        m_buy_queue.clear();
        m_buy_waiting_menu = false;
        if (player.pawn != m_pawn || !m_was_alive || respawned)
        {
            ++m_life;
            m_spawned_at = now;
            arm_dm_buy(now, false);
        }
        if (teleported) release_keys();
        m_pawn = player.pawn;
        m_banned.clear();
        m_hunt_target = 0;
        reset_route();
        m_player_until = {};
    }
    m_was_alive = true;
    m_previous_origin = player.origin;
    m_previous_origin_valid = player.spatial_ready;
    const bool focused = game_window_in_front();
    if (dm_auto_buy(player, now, focused))
    {
        note_idle(15);
        release_keys();
        return;
    }
    if (focused)
        auto_buy(player, now);
    else if (!m_buy_queue.empty())
    {
        m_buy_queue.clear();
        m_buy_waiting_menu = false;
        release_tapped_key(true);
    }
    if (!player.spatial_ready)
    {
        note_idle(13);
        release_keys();
        return;
    }
    if (const auto ground = flat(player.velocity); ground.length() > 60.0f)
    {
        const auto blended = m_heading * 0.95f + flat_direction(ground) * 0.05f;
        m_heading = flat_direction(blended);
    }
    {
        std::scoped_lock lock(m_route_mutex);
        m_last_origin = player.origin;
    }

    record(player, now);
    if (m_recording_active)
    {
        note_idle(8);
        release_keys();
        if (player.view_ready) look(player, {}, true, now);
        return;
    }
    if (cfg.mode == config::general_profile::walk_bot::recorded || cfg.show_recordings)
    {
        const auto level = game::level().name();
        auto map = level ? *level : std::string{};
        if (const auto slash = map.find_last_of("/\\"); slash != std::string::npos)
            map = map.substr(slash + 1);
        if (const auto dot = map.find_last_of('.'); dot != std::string::npos)
            map.resize(dot);
        if (map != m_recordings_map || player.team != m_recordings_team)
            load_recordings(map, player.team);
    }

    const bool ui_open = game_ui_open(player);
    const bool movement_taken =
        auto_stop().active() || nade_helper().movement_taken() || !m_buy_queue.empty();
    bool player_moving = false;
    for (const auto* control : {&m_forward, &m_back, &m_left, &m_right})
        if (control->binding.device == game::input_device::keyboard && control->binding.virtual_key &&
            !control->pressed && platform::windows::bound_input().physical_key_down(control->binding.virtual_key))
            player_moving = true;
    if (player_moving)
        m_player_until = now + std::chrono::milliseconds(1500);

    if (!graph || graph->areas().empty())
    {
        note_idle(1);
        release_keys();
        return;
    }

    std::shared_ptr<const path> route;
    {
        std::scoped_lock lock(m_route_mutex);
        route = m_path;
    }
    const auto mode = cfg.mode;
    if (!ui_open && focused && cfg.hunt)
        (void)plan_hunt(*graph, player, now);
    {
        std::scoped_lock lock(m_route_mutex);
        route = m_path;
    }
    if (!route)
    {
        if (now < m_next_plan)
        {
            release_keys();
            return;
        }
        const bool planned = (mode == config::general_profile::walk_bot::recorded && plan_recording(*graph, player)) ||
                             plan_random(*graph, player);
        if (!planned)
        {
            note_idle(5);
            m_next_plan = now + std::chrono::milliseconds(500);
            release_keys();
            return;
        }
        std::scoped_lock lock(m_route_mutex);
        route = m_path;
    }

    autofire.active = cfg.autofire && player.view_ready && focused && !ui_open;
    if (!focused || ui_open || movement_taken || now < m_player_until)
    {
        m_headway.reset();
        m_stuck_since = {};
        m_off_path_since = {};
        note_idle(!focused ? 2u : ui_open ? 6u : movement_taken ? 4u : 7u);
        release_keys();
        if (player.view_ready) look(player, {}, true, now);
        return;
    }
    if (!player.view_ready)
    {
        note_idle(14);
        release_keys();
        return;
    }
    gate_movement(true);

    const auto fight = combat(player, now);
    if (fight.what == combat_plan::kind::engage)
    {
        note_idle(9);
        for (auto* control : {&m_forward, &m_back, &m_left, &m_right, &m_duck, &m_jump})
            (void)set_control(*control, false);
        look(player, fight.view, false, now);
        return;
    }
    if (!route || route->size() < 2)
    {
        note_idle(5);
        if (route) reset_route();
        release_keys();
        return;
    }
    m_idle_reason = 0;
    scan_obstacles(*route, player, now);
    const auto view = drive(*graph, *route, player, now);
    {
        std::scoped_lock lock(m_route_mutex);
        if (m_path != route)
        {
            look(player, fight.what == combat_plan::kind::react ? fight.view : view, false, now);
            return;
        }
    }

    const auto progress = m_progress.load(std::memory_order_acquire);
    if (progress >= route->back().distance - 24.0f && distance_2d(player.origin, route->back().position) < 40.0f)
    {
        m_recent.push_back(route->back().position);
        if (m_recent.size() > 6)
            m_recent.pop_front();
        release_keys();
        reset_route();
        return;
    }
    const bool pressing = m_forward.pressed || m_back.pressed || m_left.pressed || m_right.pressed;
    watch_progress(*graph, *route, player, now, pressing);
    auto_reload(player, route.get(), now);
    look(player, fight.what == combat_plan::kind::react ? fight.view : frame_corridor(*route, player, view, now), false,
         now);
}
}
