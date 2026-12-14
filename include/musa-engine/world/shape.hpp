#pragma once

#include <array>

#include "musa-engine/assets/mesh.hpp"

namespace musa::world {

inline constexpr unsigned kMaxShapeSpheres = 8;

struct Sphere {
    math::Vec3 center;
    float radius = 0.0f;
};

struct Shape {
    std::array<Sphere, kMaxShapeSpheres> spheres{};
    unsigned count = 0;
    float reach = 0.0f;
};

Shape fit_shape(const assets::MeshData& mesh, unsigned bands, float tightness);

}
