#pragma once

#include "musa-engine/assets/mesh.hpp"

namespace musa::assets {

MeshData simplify(const MeshData& source, float triangle_ratio);

}
