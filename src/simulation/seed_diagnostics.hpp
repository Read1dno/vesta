#pragma once

#include <game/memory/memory_services.hpp>

#include <iosfwd>

namespace simulation::seed_diagnostics
{
int report(std::ostream& out, const game::attach_status& attached);
}
