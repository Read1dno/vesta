#pragma once

#include <memory>

namespace ui::hud
{
class panels
{
public:
    panels();
    ~panels();
    panels(const panels&) = delete;
    panels& operator=(const panels&) = delete;

    void draw_watermark(bool interactive);
    void draw_spectator_list(bool interactive);
    void draw_event_log(bool interactive);
    void draw_system_notices(bool interactive);
    void draw_keybind_list(bool interactive);
    void draw_bomb_info(bool interactive);

private:
    struct state;
    std::unique_ptr<state> m_state;
};
}
