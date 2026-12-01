#include <stdafx.hpp>
#include <features/misc/walk_bot_detail.hpp>
#include <config/misc.hpp>
#include <config/settings.hpp>
#include <features/aimbot/aimbot.hpp>
#include <features/aimbot/flick_profile.hpp>
#include <features/trigger/seed_trigger.hpp>
#include <foundation/identity.hpp>
#include <game/memory/bound_services.hpp>
#include <game/state/services.hpp>
#include <platform/windows/input.hpp>
#include <simulation/collision.hpp>
#include <simulation/nav_mesh.hpp>

#include <algorithm>

namespace features::misc
{
using namespace walk_detail;

void walk_bot_t::look(const player_state& player, const gaze& target, const bool blocked, const clock::time_point now)
{
    const auto snapshot = config::get_runtime_snapshot();
    if (!snapshot || !snapshot->general.m_walk_bot.look)
    {
        m_nav_pitch = m_nav_yaw = {};
        m_nav_goal = {};
        m_nav_pitch_window = m_nav_yaw_window = {};
        m_view_pending = {};
        m_view_observed_valid = false;
        m_mouse_remainder = {};
        m_corridor_view = {};
        return;
    }
    const bool travelling = target.how == gaze::mode::route;
    const bool navigation = travelling || target.how == gaze::mode::fixed_pitch;
    if (now - m_view_last_step < (navigation ? std::chrono::milliseconds(8) : std::chrono::milliseconds(4)))
        return;
    const auto dt = m_view_last_step == clock::time_point{}
                        ? 0.004f
                        : std::clamp(std::chrono::duration<float>(now - m_view_last_step).count(), 0.001f, 0.05f);
    m_view_last_step = now;

    bool foreign = false;
    if (m_view_observed_valid)
    {
        const foundation::vec2 seen{player.view.x - m_view_observed.x,
                                    foundation::wrap_yaw(player.view.y - m_view_observed.y)};
        if (navigation)
        {
            const foundation::vec2 remaining{walk_logic::observed_axis_pending(m_view_pending.x, seen.x),
                                            walk_logic::observed_axis_pending(m_view_pending.y, seen.y)};
            const auto explained = m_view_pending - remaining;
            const auto unexplained = std::hypot(seen.x - explained.x, seen.y - explained.y);
            m_view_pending = remaining;
            foreign = std::isfinite(unexplained) && unexplained > 0.35f;
        }
        else
        {
            const auto pending_sqr = m_view_pending.x * m_view_pending.x + m_view_pending.y * m_view_pending.y;
            const auto consumed =
                pending_sqr > 1e-6f
                    ? std::clamp((seen.x * m_view_pending.x + seen.y * m_view_pending.y) / pending_sqr, 0.0f, 1.0f)
                    : 0.0f;
            const auto unexplained = std::hypot(seen.x - m_view_pending.x * consumed, seen.y - m_view_pending.y * consumed);
            m_view_pending = {m_view_pending.x * (1.0f - consumed), m_view_pending.y * (1.0f - consumed)};
            foreign = std::isfinite(unexplained) && unexplained > 0.35f;
        }
    }
    m_view_observed = player.view;
    m_view_observed_valid = true;

    const auto& aim = features::aimbot::aim();
    const bool engaged = recent(aim.view_engaged_ticks(), now, std::chrono::milliseconds(250));
    if (engaged)
        m_view_target = aim.view_engaged_target();
    const bool target_dead = m_view_target && game::bound_memory().process.load<std::int32_t>(
                                                  m_view_target + SCHEMA("C_BaseEntity", "m_iHealth"_id)) <= 0;
    const bool aim_holds = (engaged && !target_dead) || features::trigger::seed_trigger().input_pending();
    const bool pointer_busy =
        recent(platform::windows::bound_input().foreign_pointer_ticks(), now, std::chrono::milliseconds(200));
    foreign = (foreign && !target_dead) || aim_holds || (pointer_busy && !target_dead);
    const bool own_view = !navigation &&
        (target.how == gaze::mode::fight || now - m_hit_at < std::chrono::milliseconds(500));
    if (own_view)
    {
        foreign = false;
        m_view_resume_at = std::min(m_view_resume_at, now);
    }

    if (blocked || foreign)
    {
        if (!m_view_holding)
        {
            m_view_holding = true;
            m_view_pause = navigation ? std::chrono::milliseconds(260)
                                      : std::chrono::milliseconds(std::uniform_int_distribution<int>(450, 1200)(m_random));
        }
        m_view_resume_at = now + m_view_pause;
        m_view_ramp_from = m_view_resume_at;
        m_view_velocity = {};
        m_view_pending = {};
        m_mouse_remainder = {};
        m_turn_active = false;
        m_nav_pitch = m_nav_yaw = {};
        m_nav_goal = {};
        m_nav_pitch_window = m_nav_yaw_window = {};
        return;
    }
    if (target_dead && m_view_holding)
    {
        m_view_resume_at = now;
        m_view_ramp_from = now;
    }
    if (target_dead)
        m_view_target = 0;
    m_view_holding = false;
    if (now < m_view_resume_at)
        return;

    const auto to = target.point - player.eye;
    const auto horizontal = std::hypot(to.x, to.y);
    if (horizontal < 8.0f && navigation)
    {
        m_turn_active = false;
        m_nav_pitch = m_nav_yaw = {};
        m_nav_goal = {};
        m_nav_pitch_window = m_nav_yaw_window = {};
        return;
    }
    const auto target_yaw = degrees(std::atan2(to.y, to.x));
    float target_pitch = target.how == gaze::mode::fixed_pitch
        ? target.pitch
        : -degrees(std::atan2(to.z, horizontal));
    target_pitch = std::clamp(target_pitch, -80.0f, 80.0f);
    if (travelling)
        target_pitch = std::clamp(target_pitch, -18.0f, 24.0f);
    const foundation::vec2 error{target_pitch - player.view.x, walk_logic::turn_error(target_yaw, player.view.y)};
    foundation::vec2 step{};
    if (navigation)
    {
        m_turn_active = false;


        const auto goal = m_nav_goal.update({target_pitch, target_yaw}, dt);
        const auto pitch_error = goal.x - player.view.x - std::clamp(m_view_pending.x, -12.0f, 12.0f);
        const auto yaw_error = walk_logic::turn_error(goal.y, player.view.y + std::clamp(m_view_pending.y, -18.0f, 18.0f));
        const auto speed = std::clamp(snapshot->general.m_walk_bot.aim_speed, 0.4f, 2.5f);
        const auto pitch_adjust = travelling ? m_nav_pitch_window.correction(pitch_error, 2.4f, 1.0f) : pitch_error;
        const auto yaw_adjust = travelling ? m_nav_yaw_window.correction(yaw_error, 4.5f, 2.0f) : yaw_error;
        step.x = m_nav_pitch.step(pitch_adjust, dt, 120.0f * speed, 780.0f * speed, 0.36f);
        step.y = m_nav_yaw.step(yaw_adjust, dt, 310.0f * speed, 1520.0f * speed, 0.48f);
        if (std::abs(pitch_adjust) <= 0.36f) m_mouse_remainder.y = 0.0f;
        if (std::abs(yaw_adjust) <= 0.48f) m_mouse_remainder.x = 0.0f;
    }
    else
    {
        m_nav_pitch = m_nav_yaw = {};
        m_nav_goal = {};
        m_nav_pitch_window = m_nav_yaw_window = {};
        m_corridor_view = {};
        const auto error_size = std::hypot(error.x, error.y);

        const auto snapshot_speed = snapshot->general.m_walk_bot.aim_speed;
        const bool fight = target.how == gaze::mode::fight;
        const bool checking = target.how == gaze::mode::aim;
        const auto urgency = std::clamp(target.urgency, 0.0f, 1.0f);
        const auto hand_speed = std::clamp(snapshot_speed, 0.4f, 2.5f) * (fight      ? 1.3f
                                                                          : checking ? 0.35f + 0.65f * urgency
                                                                                     : 0.45f);
        const auto turn_threshold = fight ? 2.0f : checking ? 3.0f : 5.0f;
        const foundation::vec2 goal{target_pitch, target_yaw};
        const bool new_spot = target.point.distance(m_turn_point) > (fight ? 96.0f : 48.0f);
        if (error_size > turn_threshold && new_spot)
        {
            m_turn_point = target.point;
            m_turn_active = true;
            m_turn_progress = 0.0f;
            m_turn_duration = features::aimbot::flick::duration(error_size, hand_speed) *
                              std::uniform_real_distribution<float>(0.92f, 1.1f)(m_random);
            m_turn_curve = std::uniform_real_distribution<float>(-0.12f, 0.12f)(m_random);
            m_turn_goal = goal;
        }
        if (m_turn_active)
        {
            const auto from = m_turn_progress;
            const auto next = std::min(1.0f, from + dt / std::max(m_turn_duration, 1e-3f));
            const auto share = features::aimbot::flick::share(from, next);
            m_turn_progress = next;
            step = {error.x * share, error.y * share};
            const auto arc = m_turn_curve * std::sin(next * std::numbers::pi_v<float>);
            step = {step.x + step.y * arc, step.y - step.x * arc};
            if (next >= 1.0f)
                m_turn_active = false;
        }
        else
        {
            const auto tau = fight ? 0.04f : checking ? 0.35f - 0.2f * urgency : 0.25f;
            const auto blend = 1.0f - std::exp(-dt / tau);
            step = {error.x * blend, error.y * blend};
        }
    }
    const auto ramp_t = std::clamp(std::chrono::duration<float>(now - m_view_ramp_from).count() / 0.25f, 0.0f, 1.0f);
    const auto ramp = navigation ? 1.0f : ramp_t * ramp_t * (3.0f - 2.0f * ramp_t);
    step = {step.x * ramp, step.y * ramp};
    m_view_velocity = {step.x / dt, step.y / dt};

    constexpr float k_m_yaw = 0.022f;
    const auto sensitivity = game::variables().get<float>(CONVAR("sensitivity"_id));
    const auto fov_adjust = game::bound_memory().process.load<float>(
        player.pawn + SCHEMA("C_BasePlayerPawn", "m_flFOVSensitivityAdjust"_id));
    const auto per_count = sensitivity * k_m_yaw * (fov_adjust > 0.0f && std::isfinite(fov_adjust) ? fov_adjust : 1.0f);
    if (!(per_count > 0.0f) || !std::isfinite(per_count))
        return;
    m_mouse_remainder.x += -m_view_velocity.y * dt / per_count;
    m_mouse_remainder.y += m_view_velocity.x * dt / per_count;
    const auto dx = static_cast<int>(m_mouse_remainder.x);
    const auto dy = static_cast<int>(m_mouse_remainder.y);
    if ((dx || dy) && platform::windows::bound_input().walker_pointer(dx, dy))
    {
        m_mouse_remainder.x -= static_cast<float>(dx);
        m_mouse_remainder.y -= static_cast<float>(dy);
        m_view_pending = {m_view_pending.x + static_cast<float>(dy) * per_count,
                          m_view_pending.y - static_cast<float>(dx) * per_count};
    }
    else if (dx || dy)
    {
        m_mouse_remainder = {};
        m_view_velocity = {};
        m_nav_pitch = m_nav_yaw = {};
        m_nav_goal = {};
        m_nav_pitch_window = m_nav_yaw_window = {};
    }
}

walk_bot_t::gaze walk_bot_t::frame_corridor(const path& route, const player_state& player,
                                           const gaze& along, const clock::time_point now)
{
    if (along.how != gaze::mode::route || player.on_ladder)
    {
        m_corridor_view = {};
        return along;
    }
    const auto guide = along.point - player.eye;
    const auto reach = std::hypot(guide.x, guide.y);
    if (reach < 8.0f)
        return along;
    const foundation::vec2 course{-degrees(std::atan2(guide.z, reach)), degrees(std::atan2(guide.y, guide.x))};
    const auto progress = m_progress.load(std::memory_order_acquire);
    if (m_corridor_view.needs_sample(progress, course.y, m_turning_to_route, now))
    {
        std::optional<float> opening;
        const auto& world = simulation::collision();
        if (player.on_ground && !m_turning_to_route && world.valid())
        {


            auto cap = route.back().distance;
            const auto first = std::lower_bound(route.begin(), route.end(), progress,
                [](const auto& point, float at) { return point.distance < at; });
            for (auto it = first; it != route.end() && it->distance <= progress + 220.0f; ++it)
                if (it->act != action::none || it->in_action)
                {
                    cap = it->distance;
                    break;
                }
            for (const auto offset : {210.0f, 165.0f, 125.0f})
            {
                if (progress + offset > cap)
                    continue;
                const auto point = point_at(route, progress + offset) + foundation::vec3{0.0f, 0.0f, k_eye_height};
                const auto delta = point - player.eye;
                const auto yaw = degrees(std::atan2(delta.y, delta.x));
                const auto angle = std::abs(walk_logic::turn_error(yaw, course.y));
                if (flat(delta).length_sqr() >= 84.0f * 84.0f && angle >= 7.0f && angle <= 28.0f &&
                    !world.trace_ray(player.eye, point).hit)
                {
                    opening = yaw;
                    break;
                }
            }
        }
        m_corridor_view.sample(progress, course, {player.view.x, player.view.y}, opening, m_turning_to_route, now);
    }
    const auto angles = m_corridor_view.angles;
    const auto yaw = angles.y * std::numbers::pi_v<float> / 180.0f;
    const auto pitch = std::clamp(angles.x, -18.0f, 24.0f) * std::numbers::pi_v<float> / 180.0f;
    constexpr float distance = 128.0f;
    return {gaze::mode::route, player.eye + foundation::vec3{std::cos(yaw) * distance, std::sin(yaw) * distance,
                                                            -std::tan(pitch) * distance}};
}
}
