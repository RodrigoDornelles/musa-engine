#include "musa-engine/backend/assets/mesh.hpp"

#include <cmath>
#include <algorithm>
#include <utility>

namespace musa::assets {

using math::Vec3;
using math::Vec4;

std::int8_t pack_normal_component(float value) {
    return static_cast<std::int8_t>(static_cast<int>(math::clamp(value, -1.0f, 1.0f) * 127.0f + (value < 0 ? -0.5f : 0.5f)));
}

void set_sway(Vertex& vertex, float weight) { vertex.normal[3] = pack_normal_component(weight / kMaxSway); }

float sway_of(const Vertex& vertex) { return static_cast<float>(vertex.normal[3]) / 127.0f * kMaxSway; }

Vertex make_vertex(Vec3 position, Vec3 normal, float u, float v, Vec4 color) {
    Vertex vertex{};
    vertex.position[0] = position.x();
    vertex.position[1] = position.y();
    vertex.position[2] = position.z();
    vertex.normal[0] = pack_normal_component(normal.x());
    vertex.normal[1] = pack_normal_component(normal.y());
    vertex.normal[2] = pack_normal_component(normal.z());
    vertex.uv[0] = static_cast<std::int16_t>(std::lround(std::clamp(u, -kMaxUv, kMaxUv) * kUvScale));
    vertex.uv[1] = static_cast<std::int16_t>(std::lround(std::clamp(v, -kMaxUv, kMaxUv) * kUvScale));
    for (int i = 0; i < 4; ++i) {
        vertex.color[i] = static_cast<std::uint8_t>(math::clamp(color[i], 0.0f, 1.0f) * 255.0f + 0.5f);
    }
    return vertex;
}

Vec3 position_of(const Vertex& vertex) { return {vertex.position[0], vertex.position[1], vertex.position[2]}; }

void recompute_smooth_normals(MeshData& mesh) {
    std::vector<Vec3> sums(mesh.vertices.size());
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const Vec3 a = position_of(mesh.vertices[mesh.indices[i]]);
        const Vec3 b = position_of(mesh.vertices[mesh.indices[i + 1]]);
        const Vec3 c = position_of(mesh.vertices[mesh.indices[i + 2]]);
        const Vec3 face = math::cross(b - a, c - a);
        for (std::size_t k = 0; k < 3; ++k) sums[mesh.indices[i + k]] = sums[mesh.indices[i + k]] + face;
    }
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        const Vec3 n = math::normalized(sums[i]);
        mesh.vertices[i].normal[0] = pack_normal_component(n.x());
        mesh.vertices[i].normal[1] = pack_normal_component(n.y());
        mesh.vertices[i].normal[2] = pack_normal_component(n.z());
    }
}

MeshData flatten(const MeshData& mesh) {
    MeshData out;
    out.vertices.reserve(mesh.indices.size());
    out.indices.reserve(mesh.indices.size());
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        Vertex triangle[3] = {mesh.vertices[mesh.indices[i]], mesh.vertices[mesh.indices[i + 1]], mesh.vertices[mesh.indices[i + 2]]};
        const Vec3 n = math::normalized(math::cross(position_of(triangle[1]) - position_of(triangle[0]), position_of(triangle[2]) - position_of(triangle[0])));
        for (Vertex& vertex : triangle) {
            vertex.normal[0] = pack_normal_component(n.x());
            vertex.normal[1] = pack_normal_component(n.y());
            vertex.normal[2] = pack_normal_component(n.z());
            out.indices.push_back(static_cast<std::uint16_t>(out.vertices.size()));
            out.vertices.push_back(vertex);
        }
    }
    return out;
}

void orient_outward(MeshData& mesh) {
    if (mesh.vertices.empty()) return;
    float low = 1e30f, high = -1e30f;
    for (const Vertex& vertex : mesh.vertices) {
        low = std::min(low, vertex.position[1]);
        high = std::max(high, vertex.position[1]);
    }
    const float span = std::max(high - low, 1e-4f);
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const Vec3 a = position_of(mesh.vertices[mesh.indices[i]]);
        const Vec3 b = position_of(mesh.vertices[mesh.indices[i + 1]]);
        const Vec3 c = position_of(mesh.vertices[mesh.indices[i + 2]]);
        const Vec3 normal = math::cross(b - a, c - a);
        const Vec3 centre = (a + b + c) * (1.0f / 3.0f);
        const float axis_y = low + span * math::clamp((centre.y() - low) / span, 0.25f, 0.7f);
        const Vec3 outward = centre - Vec3{0.0f, axis_y, 0.0f};
        if (math::dot(normal, outward) < 0.0f) std::swap(mesh.indices[i + 1], mesh.indices[i + 2]);
    }
}

void bake_height_shade(MeshData& mesh, float floor) {
    float low = 1e30f, high = -1e30f;
    for (const Vertex& vertex : mesh.vertices) {
        low = std::min(low, vertex.position[1]);
        high = std::max(high, vertex.position[1]);
    }
    const float span = std::max(high - low, 1e-4f);
    for (Vertex& vertex : mesh.vertices) {
        const float t = math::clamp((vertex.position[1] - low) / span / 0.6f, 0.0f, 1.0f);
        const float shade = floor + (1.0f - floor) * t * t * (3.0f - 2.0f * t);
        for (int k = 0; k < 3; ++k) vertex.color[k] = static_cast<std::uint8_t>(static_cast<float>(vertex.color[k]) * shade + 0.5f);
    }
}

}
