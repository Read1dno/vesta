#pragma once
#include <algorithm>
#include <chrono>

namespace simulation
{
class seed_reaction
{
public:
    using clock = std::chrono::steady_clock;
    static constexpr int maximum_delay_ms = 1000;

    void observe(bool active, clock::time_point now) noexcept
    {
        if (!active)
        {
            reset();
            return;
        }
        if (!m_active || now < m_last_observed)
            m_activated_at = now;
        m_active = true;
        m_last_observed = now;
    }

    [[nodiscard]] bool ready(clock::time_point now, int delay_ms) const noexcept
    {
        return m_active && now >= m_activated_at &&
               now - m_activated_at >= std::chrono::milliseconds(std::clamp(delay_ms, 0, maximum_delay_ms));
    }

    void reset() noexcept
    {
        m_active = false;
        m_activated_at = {};
        m_last_observed = {};
    }

    [[nodiscard]] bool empty() const noexcept { return !m_active; }

private:
    bool m_active{};
    clock::time_point m_activated_at{};
    clock::time_point m_last_observed{};
};
}
