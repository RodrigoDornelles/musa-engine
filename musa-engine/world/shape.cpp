#include "musa-engine/world/shape.hpp"

#include <algorithm>
#include <cmath>

namespace musa::world {

using math::Vec3;

Shape fit_shape(const assets::MeshData& mesh, unsigned bands, float tightness) {
    Shape shape;
    if (mesh.vertices.empty()) return shape;
    bands = std::clamp(bands, 1u, kMaxShapeSpheres);

    float low = 1e30f, high = -1e30f;
    for (const assets::Vertex& vertex : mesh.vertices) {
        low = std::min(low, vertex.position[1]);
        high = std::max(high, vertex.position[1]);
    }
    const float span = std::max(high - low, 1e-4f);

    for (unsigned band = 0; band < bands; ++band) {
        const float from = low + span * static_cast<float>(band) / static_cast<float>(bands);
        const float to = low + span * static_cast<float>(band + 1) / static_cast<float>(bands);
        Vec3 sum;
        unsigned members = 0;
        for (const assets::Vertex& vertex : mesh.vertices) {
            const float y = vertex.position[1];
            if (y < from || (y >= to && band + 1 < bands) || y > to) continue;
            sum = sum + assets::position_of(vertex);
            ++members;
        }
        if (members < 3) continue;
        const Vec3 center = sum / static_cast<float>(members);
        float radius = 0.0f;
        for (const assets::Vertex& vertex : mesh.vertices) {
            const float y = vertex.position[1];
            if (y < from || (y >= to && band + 1 < bands) || y > to) continue;
            radius = std::max(radius, math::length(assets::position_of(vertex) - center));
        }
        Sphere& sphere = shape.spheres[shape.count++];
        sphere.center = center;
        sphere.radius = radius * tightness;
        shape.reach = std::max(shape.reach, __builtin_sqrtf(center.x() * center.x() + center.z() * center.z()) + sphere.radius);
    }
    return shape;
}

}
