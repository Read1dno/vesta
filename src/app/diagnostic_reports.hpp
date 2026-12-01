#pragma once

#include <optional>

namespace app
{
[[nodiscard]] std::optional<int> run_diagnostic_report(int argc, char** argv);
}
