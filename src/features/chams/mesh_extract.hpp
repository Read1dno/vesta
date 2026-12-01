#pragma once

#include <features/chams/mesh.hpp>
#include <assets/vpk.hpp>
#include <foundation/math/vector.hpp>

#include <string>
#include <vector>

namespace features::chams
{

[[nodiscard]] skinned_mesh extract_mesh(assets::vpk_archive& vpk, const std::string& model_path);

struct model_hitbox
{
    int index{-1};
    int bone{-1};
    std::string name{};
    foundation::vec3 mins{};
    foundation::vec3 maxs{};
    float radius{};
};

[[nodiscard]] std::vector<model_hitbox> extract_hitboxes(assets::vpk_archive& vpk, const std::string& model_path,
                                                         const skinned_mesh& mesh);

}
