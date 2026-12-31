#include "musa-engine/backend/assets/procedural.hpp"

#include "musa-engine/common/math/random.hpp"
#include "musa-engine/common/math/trig.hpp"

namespace musa::assets {

using math::Vec2;
using math::Vec3;
using math::Vec4;

namespace {

constexpr float kBladeSway = 2.0f;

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

Result<MeshData> build_voxels(unsigned nx, unsigned ny, unsigned nz, float cell, std::span<const std::uint8_t> cells, std::span<const Vec4> palette, float shade) {
    if (nx == 0 || ny == 0 || nz == 0 || cells.size() != static_cast<std::size_t>(nx) * ny * nz) return failure("voxel grid size does not match its cells");
    const int dims[3] = {static_cast<int>(nx), static_cast<int>(ny), static_cast<int>(nz)};
    const auto at = [&](int x, int y, int z) -> std::uint8_t {
        if (x < 0 || y < 0 || z < 0 || x >= dims[0] || y >= dims[1] || z >= dims[2]) return 0;
        return cells[static_cast<std::size_t>(x) + static_cast<std::size_t>(y) * nx + static_cast<std::size_t>(z) * nx * ny];
    };
    const Vec3 origin{-0.5f * cell * static_cast<float>(nx), -0.5f * cell * static_cast<float>(ny), -0.5f * cell * static_cast<float>(nz)};
    MeshData mesh;
    for (int z = 0; z < dims[2]; ++z) {
        for (int y = 0; y < dims[1]; ++y) {
            for (int x = 0; x < dims[0]; ++x) {
                const std::uint8_t id = at(x, y, z);
                if (id == 0) continue;
                const Vec4 base = id <= palette.size() ? palette[id - 1] : Vec4{1, 0, 1, 1};
                const unsigned hash = static_cast<unsigned>((x * 73856093) ^ (y * 19349663) ^ (z * 83492791)) & 255u;
                const float tone = 1.0f - shade * static_cast<float>(hash) / 255.0f;
                const Vec4 color{base.x() * tone, base.y() * tone, base.z() * tone, base.w()};
                for (int axis = 0; axis < 3; ++axis) {
                    for (int sign = -1; sign <= 1; sign += 2) {
                        int n[3] = {x, y, z};
                        n[axis] += sign;
                        if (at(n[0], n[1], n[2]) != 0) continue;
                        const int a = (axis + 1) % 3;
                        const int b = (axis + 2) % 3;
                        float c[3] = {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
                        const float face = c[axis] + (sign > 0 ? 1.0f : 0.0f);
                        float normal[3] = {0, 0, 0};
                        normal[axis] = static_cast<float>(sign);
                        const float corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
                        if (mesh.vertices.size() + 4 > kMaxVertices) return failure("voxel mesh needs more than 65535 vertices");
                        const auto first = static_cast<std::uint16_t>(mesh.vertices.size());
                        for (const auto& corner : corners) {
                            float p[3];
                            p[axis] = face;
                            p[a] = c[a] + corner[0];
                            p[b] = c[b] + corner[1];
                            const Vec3 position{origin.x() + p[0] * cell, origin.y() + p[1] * cell, origin.z() + p[2] * cell};
                            mesh.vertices.push_back(make_vertex(position, {normal[0], normal[1], normal[2]}, corner[0], corner[1], color));
                        }
                        const bool forward = sign > 0;
                        const std::uint16_t order[6] = {0, 1, 2, 0, 2, 3};
                        for (int k = 0; k < 6; ++k) mesh.indices.push_back(static_cast<std::uint16_t>(first + (forward ? order[k] : order[5 - k])));
                    }
                }
            }
        }
    }
    return mesh;
}

Result<MeshData> build_grid(unsigned columns, unsigned rows, float width, float depth, float amplitude, std::uint64_t seed, Vec4 color, float uv_repeat) {
    if (columns < 2 || rows < 2) return failure("grid needs at least 2 columns and 2 rows");
    if (!(uv_repeat >= -kMaxUv && uv_repeat <= kMaxUv)) return failure("grid uvRepeat goes from -31 to 31");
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

Result<MeshData> build_tuft(unsigned blades, float area, float width, float height, std::uint64_t seed, Vec4 base, Vec4 tip) {
    if (blades < 1 || blades > 21000) return failure("a tuft needs 1..21000 blades");
    math::Random random{seed};
    MeshData mesh;
    mesh.vertices.reserve(blades * 3);
    for (unsigned i = 0; i < blades; ++i) {
        const float angle = random.unit() * math::kTau;
        const float tall = height * random.range(0.55f, 1.0f);
        const float lean = tall * random.range(0.05f, 0.4f);
        const float shade = random.range(0.8f, 1.15f);
        const Vec3 across{math::cos(angle), 0, math::sin(angle)};
        const Vec3 outward{-across.z(), 0, across.x()};
        const Vec3 root{(random.unit() - 0.5f) * area, 0, (random.unit() - 0.5f) * area};
        const Vec3 corners[3] = {root - across * (width * 0.5f), root + across * (width * 0.5f), root + outward * lean + Vec3{0, tall, 0}};
        const Vec4 from{base.x() * shade, base.y() * shade, base.z() * shade, base.w()};
        const Vec4 to{tip.x() * shade, tip.y() * shade, tip.z() * shade, tip.w()};
        const Vec4 colors[3] = {from, from, to};
        const float weights[3] = {0.0f, 0.0f, kBladeSway};
        const auto first = static_cast<std::uint16_t>(mesh.vertices.size());
        for (int k = 0; k < 3; ++k) {
            Vertex vertex = make_vertex(corners[k], {0, 1, 0}, 0.0f, 0.0f, colors[k]);
            set_sway(vertex, weights[k]);
            mesh.vertices.push_back(vertex);
        }
        for (std::uint16_t k = 0; k < 3; ++k) mesh.indices.push_back(static_cast<std::uint16_t>(first + k));
    }
    return checked(std::move(mesh));
}

Result<MeshData> build_clumps(unsigned count, float area, float width, float height, std::uint64_t seed, Vec4 tint) {
    if (count < 1 || count > 8000) return failure("clumps needs 1..8000 clumps");
    math::Random random{seed};
    MeshData mesh;
    mesh.vertices.reserve(count * 8);
    for (unsigned i = 0; i < count; ++i) {
        const Vec3 root{(random.unit() - 0.5f) * area, 0.0f, (random.unit() - 0.5f) * area};
        const float yaw = random.unit() * math::kTau;
        const float size = random.range(0.75f, 1.25f);
        const float shade = random.range(0.85f, 1.1f);
        const Vec4 color{tint.x() * shade, tint.y() * shade, tint.z() * shade, tint.w()};
        for (int quad = 0; quad < 2; ++quad) {
            const float angle = yaw + static_cast<float>(quad) * math::kPi * 0.5f;
            const Vec3 across{math::cos(angle), 0, math::sin(angle)};
            const float half = width * size * 0.5f;
            const float tall = height * size;
            const auto first = static_cast<std::uint16_t>(mesh.vertices.size());
            const Vec3 corners[4] = {root - across * half, root + across * half, root + across * half + Vec3{0, tall, 0}, root - across * half + Vec3{0, tall, 0}};
            const float uv[4][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
            for (int k = 0; k < 4; ++k) {
                Vertex vertex = make_vertex(corners[k], {0, 1, 0}, uv[k][0], uv[k][1], color);
                set_sway(vertex, k < 2 ? 0.0f : kBladeSway);
                mesh.vertices.push_back(vertex);
            }
            for (std::uint16_t k : {0, 1, 2, 0, 2, 3}) mesh.indices.push_back(static_cast<std::uint16_t>(first + k));
        }
    }
    return checked(std::move(mesh));
}

Result<MeshData> build_rock(unsigned rings, unsigned segments, float radius, float roughness, std::uint64_t seed, Vec4 color) {
    auto sphere = build_sphere(rings, segments, 1.0f, color);
    if (!sphere) return sphere;
    math::Random random{seed};
    float phase[6];
    for (float& p : phase) p = random.range(0.0f, math::kTau);
    for (Vertex& vertex : sphere->vertices) {
        const Vec3 n = position_of(vertex);
        const float bump = math::sin(n.x() * 3.1f + phase[0]) * math::sin(n.y() * 2.7f + phase[1]) + math::sin(n.z() * 3.7f + phase[2]) * math::sin(n.x() * 2.3f + phase[3]) +
                           0.5f * math::sin((n.x() + n.y() + n.z()) * 5.3f + phase[4]);
        const Vec3 p = n * (radius * (1.0f + roughness * bump * 0.5f));
        vertex.position[0] = p.x();
        vertex.position[1] = p.y() * 0.7f;
        vertex.position[2] = p.z();
    }
    return checked(flatten(*sphere));
}

Result<MeshData> build_from_triangles(std::span<const Vec3> positions, std::span<const std::uint16_t> indices, std::span<const Vec4> colors, std::span<const Vec3> normals,
                                      std::span<const Vec2> uvs) {
    if (indices.size() % 3 != 0) return failure("index count must be a multiple of 3");
    for (std::uint16_t index : indices) {
        if (index >= positions.size()) return failure("index " + std::to_string(index) + " is outside the " + std::to_string(positions.size()) + " vertices");
    }
    if (!normals.empty() && normals.size() != positions.size()) return failure("one normal per position");
    if (!uvs.empty() && uvs.size() != positions.size()) return failure("one uv per position");
    MeshData mesh;
    if (colors.empty() || (colors.size() != 1 && colors.size() != positions.size())) return failure("one color, or one color per position");
    for (std::size_t i = 0; i < positions.size(); ++i) {
        const Vec3 normal = normals.empty() ? Vec3{} : math::normalized(normals[i]);
        const Vec2 uv = uvs.empty() ? Vec2{positions[i].x(), positions[i].z()} : uvs[i];
        mesh.vertices.push_back(make_vertex(positions[i], normal, uv.x(), uv.y(), colors[colors.size() == 1 ? 0 : i]));
    }
    mesh.indices.assign(indices.begin(), indices.end());
    return checked(normals.empty() ? flatten(mesh) : std::move(mesh));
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
