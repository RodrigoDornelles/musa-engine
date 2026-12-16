#pragma once

#include <array>

#include "musa-engine/backend/assets/mesh.hpp"

namespace musa::world {

inline constexpr unsigned kMaxShapeSpheres = 16;

struct Disc {
    math::Vec3 center;
    float low = 0.0f;
    float high = 0.0f;
    float radius = 0.0f;
};

struct Shape {
    std::array<Disc, kMaxShapeSpheres> discs{};
    unsigned count = 0;
    float reach = 0.0f;
};

Shape fit_shape(const assets::MeshData& mesh, unsigned bands, float tightness, float keep = 1.0f);

}
