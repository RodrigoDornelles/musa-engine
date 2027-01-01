#pragma once

#include <cstdint>
#include <vector>

#include "musa-engine/backend/assets/mesh.hpp"

namespace musa::assets {

struct Strips {
    std::vector<std::uint16_t> indices;
    std::vector<std::uint16_t> lengths;
};

std::vector<std::uint16_t> welded_indices(const MeshData& mesh);
void stripify(const std::vector<std::uint16_t>& indices, Strips& out);

}
