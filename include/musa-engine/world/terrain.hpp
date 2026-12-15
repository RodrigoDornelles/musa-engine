#pragma once

#include <cstdint>

#include "musa-engine/render/scene.hpp"

namespace musa::world {

struct Terrain {
    float amplitude = 0.0f;
    float wavelength = 100.0f;
    std::uint64_t seed = 1;
    float step = 0.0f;

    render::TerrainState state() const;
    float height(float x, float z) const;
    float exact(float x, float z) const;
};

}
