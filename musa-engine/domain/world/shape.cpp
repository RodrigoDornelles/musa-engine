#include "musa-engine/domain/world/shape.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace musa::world {

using math::Vec3;

namespace {

constexpr float kPercentile = 0.85f;

}

Shape fit_shape(const assets::MeshData& mesh, unsigned bands, float tightness, float keep) {
    Shape shape;
    if (mesh.vertices.empty()) return shape;
    bands = std::clamp(bands, 1u, kMaxShapeSpheres);

    float low = 1e30f, high = -1e30f;
    for (const assets::Vertex& vertex : mesh.vertices) {
        low = std::min(low, vertex.position[1]);
        high = std::max(high, vertex.position[1]);
    }
    const float span = std::max(high - low, 1e-4f);

    std::vector<float> distances;
    for (unsigned band = 0; band < bands; ++band) {
        if (static_cast<float>(band) / static_cast<float>(bands) >= keep) break;
        const float from = low + span * static_cast<float>(band) / static_cast<float>(bands);
        const float to = low + span * static_cast<float>(band + 1) / static_cast<float>(bands);
        const auto inside = [&](const assets::Vertex& vertex) {
            const float y = vertex.position[1];
            return y >= from && (y < to || band + 1 == bands);
        };

        float sum_x = 0.0f, sum_z = 0.0f;
        unsigned members = 0;
        for (const assets::Vertex& vertex : mesh.vertices) {
            if (!inside(vertex)) continue;
            sum_x += vertex.position[0];
            sum_z += vertex.position[2];
            ++members;
        }
        if (members < 3) continue;
        const float cx = sum_x / static_cast<float>(members), cz = sum_z / static_cast<float>(members);

        distances.clear();
        for (const assets::Vertex& vertex : mesh.vertices) {
            if (!inside(vertex)) continue;
            const float dx = vertex.position[0] - cx, dz = vertex.position[2] - cz;
            distances.push_back(__builtin_sqrtf(dx * dx + dz * dz));
        }
        const auto nth = distances.begin() + static_cast<std::ptrdiff_t>(static_cast<float>(distances.size() - 1) * kPercentile);
        std::nth_element(distances.begin(), nth, distances.end());

        Disc& disc = shape.discs[shape.count++];
        disc.center = Vec3{cx, 0.0f, cz};
        disc.low = from;
        disc.high = to;
        disc.radius = *nth * tightness;
        shape.reach = std::max(shape.reach, __builtin_sqrtf(cx * cx + cz * cz) + disc.radius);
    }
    return shape;
}

}
