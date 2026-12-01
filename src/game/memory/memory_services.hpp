#pragma once

#include <game/memory/modules.hpp>
#include <platform/windows/process.hpp>
#include <diagnostics/log.hpp>

namespace game
{
struct attach_status
{
    bool process{};
    bool schema{};
    bool addresses{};
};

struct memory_services
{
    const platform::windows::process_session& process;
    const game::module_catalog& modules;
    diagnostics::logger& log;
};
}
