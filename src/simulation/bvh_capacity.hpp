#pragma once

#include <bit>
#include <cstddef>

namespace simulation::detail
{

[[nodiscard]] constexpr std::size_t bvh_node_capacity(std::size_t items, std::size_t leaf_size)
{
    if (items == 0 || leaf_size == 0)
        return 0;
    const auto leaves = items / leaf_size + (items % leaf_size != 0);
    return std::bit_ceil(leaves) * 2 - 1;
}

}
