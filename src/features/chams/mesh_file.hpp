#pragma once

#include <features/chams/mesh.hpp>
#include <filesystem>

namespace features::chams::mesh_file
{
enum class result
{
    success,
    invalid_data,
    io_error,
    allocation_failure
};

[[nodiscard]] result load(const std::filesystem::path& path, skinned_mesh& out) noexcept;

[[nodiscard]] result save(const std::filesystem::path& path, const skinned_mesh& mesh) noexcept;
}
