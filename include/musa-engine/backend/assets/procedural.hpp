#pragma once

#include <span>

#include "musa-engine/backend/assets/mesh.hpp"
#include "musa-engine/backend/assets/pixel.hpp"
#include "musa-engine/common/result/result.hpp"

namespace musa::assets {

Result<MeshData> build_cube(math::Vec3 half_extents, math::Vec4 color);
Result<MeshData> build_grid(unsigned columns, unsigned rows, float width, float depth, float amplitude, std::uint64_t seed, math::Vec4 color, float uv_repeat);
Result<MeshData> build_sphere(unsigned rings, unsigned segments, float radius, math::Vec4 color);
Result<MeshData> build_tuft(unsigned blades, float area, float width, float height, std::uint64_t seed, math::Vec4 base, math::Vec4 tip);
Result<MeshData> build_clumps(unsigned count, float area, float width, float height, std::uint64_t seed, math::Vec4 tint);
Result<MeshData> build_rock(unsigned rings, unsigned segments, float radius, float roughness, std::uint64_t seed, math::Vec4 color);
Result<MeshData> build_voxels(unsigned nx, unsigned ny, unsigned nz, float cell, std::span<const std::uint8_t> cells, std::span<const math::Vec4> palette, float shade);
Result<MeshData> build_from_triangles(std::span<const math::Vec3> positions, std::span<const std::uint16_t> indices, std::span<const math::Vec4> colors, std::span<const math::Vec3> normals = {},
                                      std::span<const math::Vec2> uvs = {});

TextureData build_checker(int size, int cell, math::Vec4 a, math::Vec4 b, PixelFormat format);
TextureData build_noise(int size, std::uint64_t seed, math::Vec4 base, float variation, PixelFormat format);

}
