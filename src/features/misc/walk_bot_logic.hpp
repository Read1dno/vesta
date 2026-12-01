#pragma once


#include <foundation/math/vector.hpp>
#include <features/misc/buy_loadout.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace features::misc::walk_logic
{

class headway
{
public:
    using clock = std::chrono::steady_clock;
    clock::duration update(const foundation::vec3& feet, const clock::time_point now, const bool pressing,
                           const float radius = 96.0f)
    {
        const auto dx = feet.x - m_anchor.x;
        const auto dy = feet.y - m_anchor.y;
        if (!m_valid || !pressing || dx * dx + dy * dy > radius * radius)
        {
            m_anchor = feet;
            m_since = now;
            m_valid = true;
        }
        return now - m_since;
    }
    void reset() noexcept { m_valid = false; }

private:
    foundation::vec3 m_anchor{};
    clock::time_point m_since{};
    bool m_valid{};
};


struct hunt_candidate
{
    std::uintptr_t id{};
    float distance{};
};

[[nodiscard]] inline std::uintptr_t choose_hunt_target(std::span<const hunt_candidate> candidates,
                                                       const std::uintptr_t current,
                                                       const float switch_ratio = 0.5f) noexcept
{
    const hunt_candidate* best = nullptr;
    const hunt_candidate* kept = nullptr;
    for (const auto& candidate : candidates)
    {
        if (!candidate.id || !std::isfinite(candidate.distance))
            continue;
        if (!best || candidate.distance < best->distance)
            best = &candidate;
        if (candidate.id == current)
            kept = &candidate;
    }
    if (!best)
        return 0;
    if (kept && kept != best && !(best->distance < kept->distance * switch_ratio))
        return kept->id;
    return best->id;
}


struct destination_rules
{
    float min_distance{900.0f};
    float max_distance{2600.0f};
    float recent_radius{700.0f};
    float behind_penalty{1.0f};
};

[[nodiscard]] inline std::optional<float> destination_score(const foundation::vec3& player,
                                                            const foundation::vec3& heading,
                                                            const foundation::vec3& candidate,
                                                            std::span<const foundation::vec3> recent, const float noise,
                                                            const destination_rules& rules = {}) noexcept
{
    const auto dx = candidate.x - player.x;
    const auto dy = candidate.y - player.y;
    const auto distance = std::hypot(dx, dy);
    if (!std::isfinite(distance) || distance < rules.min_distance || distance > rules.max_distance)
        return std::nullopt;
    for (const auto& point : recent)
        if (std::hypot(candidate.x - point.x, candidate.y - point.y) < rules.recent_radius)
            return std::nullopt;
    float score = noise;
    const auto heading_length = std::hypot(heading.x, heading.y);
    if (heading_length > 0.1f)
    {
        const auto ahead = (dx * heading.x + dy * heading.y) / (distance * heading_length);
        score += rules.behind_penalty * 0.5f * (ahead - 1.0f);
    }
    return score;
}

[[nodiscard]] inline bool route_is_direct(const float route_length, const float straight_distance) noexcept
{
    if (!std::isfinite(route_length) || route_length <= 0.0f)
        return false;
    return route_length <= std::max(straight_distance * 2.2f, straight_distance + 900.0f);
}




[[nodiscard]] inline bool route_variant_fits(const float baseline, const float candidate) noexcept
{
    return std::isfinite(baseline) && std::isfinite(candidate) && baseline > 0.0f &&
           candidate > 0.0f && candidate <= baseline * 1.10f;
}

[[nodiscard]] inline float turn_error(const float target, const float facing) noexcept
{
    return std::remainder(target - facing, 360.0f);
}


[[nodiscard]] inline bool turn_before_travel(const bool waiting, const float error) noexcept
{
    return !std::isfinite(error) || std::abs(error) > (waiting ? 42.0f : 72.0f);
}



struct navigation_goal
{
    foundation::vec2 angles{};
    bool valid{};

    foundation::vec2 update(const foundation::vec2 target, const float dt) noexcept
    {
        if (!valid)
        {
            angles = target;
            valid = true;
            return angles;
        }
        const float yaw_error = turn_error(target.y, angles.y);
        const float yaw_tau = std::abs(yaw_error) >= 48.0f ? 0.045f : 0.14f;
        angles.x += (target.x - angles.x) * (1.0f - std::exp(-dt / 0.20f));
        angles.y = std::remainder(angles.y + yaw_error * (1.0f - std::exp(-dt / yaw_tau)), 360.0f);
        return angles;
    }
};

[[nodiscard]] inline float observed_axis_pending(const float pending, const float observed) noexcept
{

    if ((pending > 0.0f && observed > 0.0f) || (pending < 0.0f && observed < 0.0f))
        return pending - std::copysign(std::min(std::abs(pending), std::abs(observed)), pending);
    return pending;
}

struct navigation_axis
{
    float velocity{};

    float step(const float error, const float dt, const float max_speed, const float acceleration,
               const float deadband = 0.06f) noexcept
    {
        if (!std::isfinite(error) || !std::isfinite(dt) || dt <= 0.0f || std::abs(error) <= deadband ||
            !std::isfinite(max_speed) || max_speed <= 0.0f || !std::isfinite(acceleration) || acceleration <= 0.0f)
        {
            velocity = 0.0f;
            return 0.0f;
        }


        const auto room = std::abs(error);
        const auto desired = std::copysign(std::min(max_speed, std::sqrt(2.0f * acceleration * room)), error);
        const auto change = acceleration * dt;
        velocity += std::clamp(desired - velocity, -change, change);
        if (velocity * error <= 0.0f)
            return 0.0f;
        if (std::abs(velocity) * dt >= room)
        {
            velocity = 0.0f;
            return error;
        }
        return velocity * dt;
    }
};



struct corridor_view
{
    using clock = std::chrono::steady_clock;
    foundation::vec2 angles{};
    float next_progress{};
    clock::time_point next_turn{};
    bool valid{};

    [[nodiscard]] bool needs_sample(const float progress, const float course, const bool turning,
                                    const clock::time_point now) const noexcept
    {
        if (!valid)
            return true;
        if (now < next_turn)
            return false;
        return progress >= next_progress || std::abs(turn_error(course, angles.y)) > (turning ? 24.0f : 40.0f);
    }

    void sample(const float progress, const foundation::vec2 course, const foundation::vec2 facing,
                const std::optional<float> opening_yaw, const bool turning, const clock::time_point now) noexcept
    {
        if (!valid)
            angles = facing;
        if (opening_yaw && !turning && std::abs(turn_error(*opening_yaw, course.y)) <= 28.0f)
            angles.y = *opening_yaw;
        else if (turning || std::abs(turn_error(course.y, angles.y)) > 28.0f)
            angles.y = course.y;
        if (std::abs(course.x - angles.x) > 5.0f)
            angles.x = course.x;
        valid = true;
        next_progress = progress + 100.0f;
        next_turn = now + std::chrono::milliseconds(110);
    }
};



struct view_window
{
    bool moving{};
    float correction(const float error, const float start, const float stop) noexcept
    {
        const auto magnitude = std::abs(error);
        moving = magnitude > (moving ? stop : start);
        return moving ? std::copysign(magnitude - stop, error) : 0.0f;
    }
};

struct threat
{
    foundation::vec3 eye{};
    foundation::vec3 velocity{};
};

[[nodiscard]] inline bool
reload_window_safe(const std::function<foundation::vec3(float)>& own_eye_at, std::span<const threat> threats,
                   const float reload_seconds,
                   const std::function<bool(const foundation::vec3&, const foundation::vec3&)>& visible,
                   const float step = 0.2f)
{
    if (!(reload_seconds > 0.0f) || !(step > 0.0f))
        return true;
    for (float t = 0.0f; t <= reload_seconds + 1e-4f; t += step)
    {
        const auto own = own_eye_at(t);
        for (const auto& enemy : threats)
        {
            const auto position = enemy.eye + enemy.velocity * t;
            if (visible(own, position))
                return false;
        }
    }
    return true;
}

[[nodiscard]] inline bool wants_reload(const int clip, const int max_clip) noexcept
{
    return max_clip > 1 && clip >= 0 && clip * 2 < max_clip;
}


[[nodiscard]] inline std::uint16_t key_from_token(std::string_view token) noexcept
{
    std::string upper;
    upper.reserve(token.size());
    for (const auto c : token)
        upper.push_back(static_cast<char>(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c));
    if (upper.size() == 1)
    {
        const auto c = upper[0];
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            return static_cast<std::uint16_t>(c);
        return 0;
    }
    if (upper.size() >= 2 && upper[0] == 'F')
    {
        int number = 0;
        for (std::size_t i = 1; i < upper.size(); ++i)
        {
            if (upper[i] < '0' || upper[i] > '9')
                return 0;
            number = number * 10 + (upper[i] - '0');
        }
        return number >= 1 && number <= 24 ? static_cast<std::uint16_t>(0x70 + number - 1) : 0;
    }
    struct named
    {
        std::string_view name;
        std::uint16_t key;
    };
    static constexpr named k_names[]{{"ENTER", 0x0D}, {"ESC", 0x1B},   {"ESCAPE", 0x1B},   {"SPACE", 0x20},
                                     {"TAB", 0x09},   {"SHIFT", 0x10}, {"CTRL", 0x11},     {"ALT", 0x12},
                                     {"NUM0", 0x60},  {"NUM1", 0x61},  {"NUM2", 0x62},     {"NUM3", 0x63},
                                     {"NUM4", 0x64},  {"NUM5", 0x65},  {"NUM6", 0x66},     {"NUM7", 0x67},
                                     {"NUM8", 0x68},  {"NUM9", 0x69},  {"BACKSPACE", 0x08}};
    for (const auto& entry : k_names)
        if (upper == entry.name)
            return entry.key;
    return 0;
}

[[nodiscard]] inline std::vector<std::uint16_t> parse_key_sequence(std::string_view text)
{
    std::vector<std::uint16_t> keys;
    std::size_t at = 0;
    while (at < text.size())
    {
        while (at < text.size() && (text[at] == ' ' || text[at] == ',' || text[at] == '\t'))
            ++at;
        const auto start = at;
        while (at < text.size() && text[at] != ' ' && text[at] != ',' && text[at] != '\t')
            ++at;
        if (start == at)
            continue;
        const auto key = key_from_token(text.substr(start, at - start));
        if (!key)
            return {};
        keys.push_back(key);
    }
    return keys;
}


struct buy_entry
{
    bool enabled{};
    std::uint16_t definition{};
    int side{};
    int money_rule{};
    int money{};
};

enum class buy_economy { round_wallet, deathmatch };

[[nodiscard]] constexpr bool buy_entry_applies(const buy_entry& entry, const int team, const int money,
                                                const buy_economy economy = buy_economy::round_wallet) noexcept
{
    if (!entry.enabled || !entry.definition || (team != 2 && team != 3) ||
        entry.side < 0 || entry.side > 2 || entry.money_rule < 0 || entry.money_rule > 2)
        return false;
    if ((entry.side == 1 && team != 2) || (entry.side == 2 && team != 3))
        return false;


    if (economy == buy_economy::deathmatch)
        return true;
    if (money < 0)
        return false;
    if (entry.money_rule == 1 && money >= entry.money)
        return false;
    if (entry.money_rule == 2 && money < entry.money)
        return false;
    return true;
}

[[nodiscard]] inline std::vector<std::uint16_t> buy_keys(std::span<const buy_entry> entries, const int team,
                                                         const int money, const bool random_one, const float pick,
                                                         const std::uint16_t menu_key, std::span<const buy_logic::slot> loadout,
                                                         std::vector<buy_entry>* selected = nullptr,
                                                         const buy_economy economy = buy_economy::round_wallet)
{
    if (selected) selected->clear();
    std::vector<const buy_entry*> chosen;
    for (const auto& entry : entries)
        if (buy_entry_applies(entry, team, money, economy) && buy_logic::resolve(loadout, team, entry.definition))
            chosen.push_back(&entry);
    if (chosen.empty() || !menu_key)
        return {};
    if (random_one)
    {
        const auto index = std::min(static_cast<std::size_t>(std::max(pick, 0.0f) * static_cast<float>(chosen.size())),
                                    chosen.size() - 1);
        chosen = {chosen[index]};
    }
    std::vector<std::uint16_t> keys{menu_key};
    for (const auto* entry : chosen)
        if (const auto key = buy_logic::resolve(loadout, team, entry->definition))
        {
            if (selected) selected->push_back(*entry);
            keys.push_back(key->category);
            keys.push_back(key->item);
        }
    keys.push_back(menu_key);
    return keys;
}

[[nodiscard]] constexpr bool buy_attempt_expired(std::chrono::steady_clock::time_point started,
                                                std::chrono::steady_clock::time_point now) noexcept
{
    return started == std::chrono::steady_clock::time_point{} || now < started ||
           now - started >= std::chrono::seconds(8);
}

enum class dm_reset_event { none, match_started, buy_window };
struct dm_reset_watch
{
    std::optional<bool> warmup{};
    std::optional<float> round_start{};
    bool had_sample{}, window_open{};

    constexpr dm_reset_event sample(std::optional<bool> current_warmup, std::optional<float> current_start,
                                    bool can_buy, bool pistol_only, bool buyer_idle) noexcept
    {
        const bool ended = warmup == true && current_warmup == false;
        const bool new_round = current_warmup == false && round_start && current_start &&
                               *current_start > *round_start;
        const bool new_window = had_sample && !window_open && can_buy && pistol_only && buyer_idle;
        if (current_warmup) warmup = current_warmup;
        if (current_start) round_start = current_start;
        had_sample = true;
        window_open = can_buy;
        if (ended || new_round) return dm_reset_event::match_started;
        return new_window ? dm_reset_event::buy_window : dm_reset_event::none;
    }
};

enum class dm_buy_phase { settle, opening, targeting, verifying, closing, done };
enum class dm_buy_action { release, hold, open, target, verify, close };
struct dm_buy_observation
{
    std::chrono::milliseconds life_age{}, phase_age{};
    bool configured{}, authorized{}, immune{}, moved{}, main_weapon{};
    bool closed_and_captured{}, menu_open{}, clicked{}, acquired{};
    bool after_match_reset{}, pistol_only{};
};

[[nodiscard]] constexpr dm_buy_action next_dm_buy(dm_buy_phase phase, const dm_buy_observation& seen) noexcept
{
    using enum dm_buy_action;
    using namespace std::chrono_literals;
    if (!seen.configured || phase == dm_buy_phase::done) return release;
    if (!seen.authorized)
        return phase == dm_buy_phase::settle && seen.life_age < 700ms && !seen.moved && !seen.main_weapon
            ? hold : release;
    if (seen.life_age >= 3000ms)
        return seen.menu_open && phase != dm_buy_phase::settle && phase != dm_buy_phase::closing ? close : release;
    switch (phase)
    {
        case dm_buy_phase::settle:


            if (seen.after_match_reset && !seen.pistol_only)
                return seen.life_age < 1400ms ? hold : release;
            if (seen.main_weapon) return release;
            if (seen.life_age < 120ms) return hold;
            if (seen.moved) return release;
            if (seen.immune && seen.closed_and_captured) return open;
            return seen.life_age < (seen.after_match_reset ? 1400ms : 700ms) ? hold : release;
        case dm_buy_phase::opening:
            if (seen.moved || !seen.immune) return seen.menu_open ? close : release;
            if (seen.menu_open) return target;
            return seen.phase_age < 850ms ? hold : release;
        case dm_buy_phase::targeting:
            if (seen.clicked) return verify;
            if (!seen.menu_open) return release;
            if (seen.moved || !seen.immune || seen.phase_age >= 1050ms) return close;
            return hold;
        case dm_buy_phase::verifying:
            if (seen.acquired || seen.phase_age >= 350ms)
                return seen.menu_open ? close : release;
            return hold;
        case dm_buy_phase::closing:
            return seen.menu_open && seen.phase_age < 450ms ? hold : release;
        case dm_buy_phase::done:
            return release;
    }
    return release;
}

[[nodiscard]] inline std::optional<buy_entry> dm_spawn_item(std::span<const buy_entry> entries, int team,
                                                            bool random_one, float pick)
{
    std::vector<buy_entry> eligible;
    for (const auto& entry : entries)
        if (buy_entry_applies(entry, team, 0, buy_economy::deathmatch)) eligible.push_back(entry);
    if (eligible.empty()) return std::nullopt;
    const auto index = random_one
        ? std::min(static_cast<std::size_t>(std::clamp(pick, 0.0f, 1.0f) * eligible.size()), eligible.size() - 1)
        : std::size_t{};
    return eligible[index];
}

[[nodiscard]] inline bool deathmatch_should_buy(const bool immune, const bool moved, const bool has_main_weapon)
{
    return immune && !moved && !has_main_weapon;
}

[[nodiscard]] constexpr bool main_weapon_type(const std::uint32_t type) noexcept
{
    return type >= 2 && type <= 6;
}


struct recorded_point
{
    enum : std::uint8_t
    {
        jump = 1,
        duck = 2,
        use = 4,
    };
    foundation::vec3 position{};
    std::uint8_t flags{};
};

struct recording
{
    std::string map{};
    int team{};
    std::vector<recorded_point> points{};
};

[[nodiscard]] inline bool should_record(const recorded_point& last, const recorded_point& next,
                                        const float spacing = 24.0f) noexcept
{
    const auto moved = std::hypot(next.position.x - last.position.x, next.position.y - last.position.y);
    return moved >= spacing || std::abs(next.position.z - last.position.z) >= 24.0f || next.flags != last.flags;
}

[[nodiscard]] inline std::string serialize(const recording& value)
{
    std::ostringstream out;
    out.precision(7);
    out << "vesta-route 1 " << value.map << ' ' << value.team << ' ' << value.points.size() << '\n';
    for (const auto& point : value.points)
        out << point.position.x << ' ' << point.position.y << ' ' << point.position.z << ' '
            << static_cast<int>(point.flags) << '\n';
    return out.str();
}

[[nodiscard]] inline std::optional<recording> parse_recording(std::string_view text)
{
    std::istringstream in{std::string{text}};
    std::string magic;
    int version{};
    recording value{};
    std::size_t count{};
    if (!(in >> magic >> version >> value.map >> value.team >> count) || magic != "vesta-route" || version != 1 ||
        count > 100000 || (value.team != 2 && value.team != 3))
        return std::nullopt;
    value.points.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        recorded_point point{};
        int flags{};
        if (!(in >> point.position.x >> point.position.y >> point.position.z >> flags) || flags < 0 || flags > 7 ||
            !std::isfinite(point.position.x) || !std::isfinite(point.position.y) || !std::isfinite(point.position.z))
            return std::nullopt;
        point.flags = static_cast<std::uint8_t>(flags);
        value.points.push_back(point);
    }
    if (value.points.size() < 2)
        return std::nullopt;
    return value;
}
}
