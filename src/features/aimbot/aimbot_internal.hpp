#pragma once

#include <game/memory/remote_pointer.hpp>
#include <foundation/identity.hpp>
#include <game/state/services.hpp>
#include <foundation/math/ray_capsule.hpp>
#include <features/aimbot/aimbot.hpp>
#include <diagnostics/journal.hpp>
#include <features/aimbot/aim_control.hpp>
#include <features/misc/auto_stop.hpp>
#include <features/visuals/event_log.hpp>
#include <game/input/bindings.hpp>
#include <game/input/action_state.hpp>
#include <simulation/aim_parts.hpp>
#include <simulation/punch_snapshot.hpp>
#include <simulation/grenade.hpp>
#include <simulation/seed_timing.hpp>
#include <simulation/seed_evaluation.hpp>
#include <simulation/shot_clock_evidence.hpp>
#include <simulation/native_velocity.hpp>
#include <simulation/shot_state.hpp>
#include <simulation/shot_trace.hpp>
#include <features/aimbot/seed_state.hpp>

#include <features/aimbot/seed_research.hpp>

namespace features::aimbot
{
using simulation::ballistics;
using simulation::ballistics_t;


struct point_buffer
{
    std::array<foundation::vec3, 7> points{};
    int count{};
};

[[nodiscard]] std::optional<bool> is_host_seed_session(std::uintptr_t controller);
[[nodiscard]] int read_seed_tick(std::uintptr_t controller, std::uintptr_t pawn, bool host_session);
[[nodiscard]] int read_seed_tick();
[[nodiscard]] point_buffer build_aim_points(const game::skeleton_reader::data::bone& bone,
                                            const game::hitbox_catalog::entry& hb, bool multipoint, int part,
                                            const config::combat_profile::multipoint_settings& settings);
[[nodiscard]] bool line_through_smoke(const foundation::vec3& start, const foundation::vec3& end);
[[nodiscard]] combat_block_reason local_block_reason(const config::combat_profile::legit_checks& checks);
[[nodiscard]] bool local_checks_blocked(const config::combat_profile::legit_checks& checks);
[[nodiscard]] bool live_target_invulnerable(std::uintptr_t pawn, const bool snapshot_value);
[[nodiscard]] float distance_fov(const config::combat_profile::aimbot& cfg, float distance_units);
[[nodiscard]] float selection_fov(const config::combat_profile::aimbot& cfg, const foundation::vec3& eye,
                                  const foundation::vec3& target);

}
