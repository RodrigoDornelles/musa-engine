#pragma once

#include <climits>
#include <cstdint>
#include <vector>

#include "musa-engine/backend/render/scene/scene.hpp"

namespace musa::world {

struct Terrain {
    float amplitude = 0.0f;
    float wavelength = 100.0f;
    std::uint64_t seed = 1;
    float step = 0.0f;

    render::TerrainState state() const;
    float height(float x, float z) const;
    float exact(float x, float z) const;

private:
    mutable render::TerrainState cached;
    mutable std::uint64_t cached_seed = ~0ull;
    mutable float cached_wavelength = -1.0f;
    mutable float cached_amplitude = -1.0f;
    struct Corner {
        std::int32_t x = INT32_MIN, z = INT32_MIN;
        float value = 0.0f;
    };
    mutable std::vector<Corner> corners;
    void refresh() const;
    float corner(std::int32_t ix, std::int32_t iz) const;
};

}
