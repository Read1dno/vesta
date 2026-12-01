#pragma once

#include <render/fonts.hpp>

#include <windows.h>

struct ID3D11Device;

namespace render
{
class presentation
{
public:
    virtual ~presentation() = default;

    [[nodiscard]] virtual const font_set& fonts() const noexcept = 0;
    [[nodiscard]] virtual bool menu_open() const noexcept = 0;
    [[nodiscard]] virtual bool combat_input_ready() const noexcept = 0;
    [[nodiscard]] virtual HWND window() const noexcept = 0;
    [[nodiscard]] virtual ID3D11Device* device() const noexcept = 0;
};

void bind_presentation(const presentation& implementation) noexcept;
[[nodiscard]] const presentation& bound_presentation() noexcept;

[[nodiscard]] inline const font_set& fonts() noexcept
{
    return bound_presentation().fonts();
}
[[nodiscard]] inline bool menu_open() noexcept
{
    return bound_presentation().menu_open();
}
[[nodiscard]] inline bool combat_input_ready() noexcept
{
    return bound_presentation().combat_input_ready();
}
[[nodiscard]] inline HWND overlay_window() noexcept
{
    return bound_presentation().window();
}
}
