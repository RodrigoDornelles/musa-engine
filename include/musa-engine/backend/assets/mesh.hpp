#pragma once

#include <cstdint>
#include <vector>

#include "musa-engine/common/math/vec.hpp"

namespace musa::assets {

struct Vertex {
    float position[3];
    std::int8_t normal[4];
    std::int16_t uv[2];
    std::uint8_t color[4];
};

static_assert(sizeof(Vertex) == 24);

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<std::uint16_t> indices;
};

constexpr std::size_t kMaxVertices = 65535;

constexpr float kMaxSway = 2.0f;

constexpr float kUvScale = 1024.0f;
constexpr float kMaxUv = 32767.0f / kUvScale;

std::int8_t pack_normal_component(float value);
void set_sway(Vertex& vertex, float weight);
float sway_of(const Vertex& vertex);
Vertex make_vertex(math::Vec3 position, math::Vec3 normal, float u, float v, math::Vec4 color);
math::Vec3 position_of(const Vertex& vertex);
void recompute_smooth_normals(MeshData& mesh);
MeshData flatten(const MeshData& mesh);
void orient_outward(MeshData& mesh);
void bake_height_shade(MeshData& mesh, float floor);

}
