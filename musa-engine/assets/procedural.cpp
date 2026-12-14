#include "musa-engine/assets/procedural.hpp"

#include "musa-engine/math/random.hpp"
#include "musa-engine/math/trig.hpp"

namespace musa::assets {

using math::Vec3;
using math::Vec4;

namespace {

unsigned channel(float value) { return static_cast<unsigned>(math::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f); }

Result<MeshData> checked(MeshData mesh) {
    if (mesh.vertices.size() > kMaxVertices) return failure("mesh needs " + std::to_string(mesh.vertices.size()) + " vertices, the limit is 65535");
    return mesh;
}

}

Result<MeshData> build_cube(Vec3 h, Vec4 color) {
    const Vec3 corners[8] = {{-h.x(), -h.y(), -h.z()}, {h.x(), -h.y(), -h.z()}, {h.x(), h.y(), -h.z()}, {-h.x(), h.y(), -h.z()},
                             {-h.x(), -h.y(), h.z()},  {h.x(), -h.y(), h.z()},  {h.x(), h.y(), h.z()},  {-h.x(), h.y(), h.z()}};
    constexpr std::uint16_t faces[36] = {4, 5, 6, 4, 6, 7, 1, 0, 3, 1, 3, 2, 0, 4, 7, 0, 7, 3, 5, 1, 2, 5, 2, 6, 3, 7, 6, 3, 6, 2, 0, 1, 5, 0, 5, 4};
    MeshData mesh;
    for (int i = 0; i < 8; ++i) mesh.vertices.push_back(make_vertex(corners[i], {}, corners[i].x() > 0 ? 1.0f : 0.0f, corners[i].y() > 0 ? 1.0f : 0.0f, color));
    mesh.indices.assign(faces, faces + 36);
    return flatten(mesh);
}

Result<MeshData> build_grid(unsigned columns, unsigned rows, float width, float depth, float amplitude, std::uint64_t seed, Vec4 color, float uv_repeat) {
    if (columns < 2 || rows < 2) return failure("grid needs at least 2 columns and 2 rows");
    math::Random random{seed};
    MeshData mesh;
    mesh.vertices.reserve(static_cast<std::size_t>(columns) * rows);
    for (unsigned r = 0; r < rows; ++r) {
        for (unsigned c = 0; c < columns; ++c) {
            const float u = static_cast<float>(c) / static_cast<float>(columns - 1);
            const float v = static_cast<float>(r) / static_cast<float>(rows - 1);
            const float height = amplitude != 0.0f ? random.range(-amplitude, amplitude) : 0.0f;
            mesh.vertices.push_back(make_vertex({(u - 0.5f) * width, height, (v - 0.5f) * depth}, {0, 1, 0}, u * uv_repeat, v * uv_repeat, color));
        }
    }
    for (unsigned r = 0; r + 1 < rows; ++r) {
        for (unsigned c = 0; c + 1 < columns; ++c) {
            const auto i = static_cast<std::uint16_t>(r * columns + c);
            const auto down = static_cast<std::uint16_t>(i + columns);
            for (std::uint16_t index : {i, down, static_cast<std::uint16_t>(i + 1), static_cast<std::uint16_t>(i + 1), down, static_cast<std::uint16_t>(down + 1)}) {
                mesh.indices.push_back(index);
            }
        }
    }
    if (amplitude != 0.0f) recompute_smooth_normals(mesh);
    return checked(std::move(mesh));
}

Result<MeshData> build_sphere(unsigned rings, unsigned segments, float radius, Vec4 color) {
    if (rings < 2 || segments < 3) return failure("sphere needs at least 2 rings and 3 segments");
    MeshData mesh;
    for (unsigned r = 0; r <= rings; ++r) {
        const float v = static_cast<float>(r) / static_cast<float>(rings);
        const float polar = v * math::kPi;
        for (unsigned s = 0; s <= segments; ++s) {
            const float u = static_cast<float>(s) / static_cast<float>(segments);
            const float azimuth = u * math::kTau;
            const Vec3 n{math::sin(polar) * math::cos(azimuth), math::cos(polar), math::sin(polar) * math::sin(azimuth)};
            mesh.vertices.push_back(make_vertex(n * radius, n, u, v, color));
        }
    }
    const unsigned stride = segments + 1;
    for (unsigned r = 0; r < rings; ++r) {
        for (unsigned s = 0; s < segments; ++s) {
            const auto a = static_cast<std::uint16_t>(r * stride + s);
            const auto b = static_cast<std::uint16_t>(a + stride);
            for (std::uint16_t index : {a, b, static_cast<std::uint16_t>(a + 1), static_cast<std::uint16_t>(a + 1), b, static_cast<std::uint16_t>(b + 1)}) {
                mesh.indices.push_back(index);
            }
        }
    }
    return checked(std::move(mesh));
}

Result<MeshData> build_from_triangles(std::span<const Vec3> positions, std::span<const std::uint16_t> indices, Vec4 color) {
    if (indices.size() % 3 != 0) return failure("index count must be a multiple of 3");
    for (std::uint16_t index : indices) {
        if (index >= positions.size()) return failure("index " + std::to_string(index) + " is outside the " + std::to_string(positions.size()) + " vertices");
    }
    MeshData mesh;
    for (const Vec3 position : positions) mesh.vertices.push_back(make_vertex(position, {}, position.x(), position.z(), color));
    mesh.indices.assign(indices.begin(), indices.end());
    return checked(flatten(mesh));
}

TextureData build_checker(int size, int cell, Vec4 a, Vec4 b, PixelFormat format) {
    TextureData texture = make_texture(size, size, format);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const Vec4& c = (((x / cell) + (y / cell)) & 1) ? b : a;
            texture.put(x, y, channel(c.x()), channel(c.y()), channel(c.z()), channel(c.w()));
        }
    }
    return texture;
}

TextureData build_noise(int size, std::uint64_t seed, Vec4 base, float variation, PixelFormat format) {
    math::Random random{seed};
    TextureData texture = make_texture(size, size, format);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float shade = 1.0f + random.range(-variation, variation);
            texture.put(x, y, channel(base.x() * shade), channel(base.y() * shade), channel(base.z() * shade), channel(base.w()));
        }
    }
    return texture;
}

}
