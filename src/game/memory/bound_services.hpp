#pragma once

#include <game/memory/addresses.hpp>
#include <game/memory/memory_services.hpp>

namespace game
{
void bind_services(const memory_services& services, const address_catalog& addresses) noexcept;

[[nodiscard]] const memory_services& bound_memory() noexcept;
[[nodiscard]] const address_catalog& bound_addresses() noexcept;
}
