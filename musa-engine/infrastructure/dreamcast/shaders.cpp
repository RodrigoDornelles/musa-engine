#include "musa-engine/infrastructure/dreamcast/shaders.hpp"

#include <algorithm>
#include <cmath>

#include <dc/fmath_base.h>

namespace musa::graphics::dreamcast {

namespace {

std::uint32_t channel(float value) { return static_cast<std::uint32_t>(math::clamp(value, 0.0f, 1.0f) * 255.0f); }

void store(float (&out)[3], math::Vec3 value) {
    out[0] = value.x();
    out[1] = value.y();
    out[2] = value.z();
}

}

std::uint32_t packed(float r, float g, float b, float a) { return channel(a) << 24 | channel(r) << 16 | channel(g) << 8 | channel(b); }

std::uint32_t fogged(std::uint32_t argb, float keep) {
    const auto scale = static_cast<std::uint32_t>(keep * 256.0f);
    return (argb & 0xff000000u) | ((((argb & 0x00ff00ffu) * scale) >> 8) & 0x00ff00ffu) | ((((argb & 0x0000ff00u) * scale) >> 8) & 0x0000ff00u);
}

Material material_of(const Scene& scene, const DrawCommand& command) {
    Material material{};
    const math::Vec4 tint = command.tint;
    material.tint[0] = tint.x(), material.tint[1] = tint.y(), material.tint[2] = tint.z(), material.tint[3] = tint.w();
    if (command.shader != 0 && command.shader < assets::kShaderBuiltinFirst) return material;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) material.rows[row][column] = command.model.columns[column][row];
    }
    store(material.toward, -scene.light.direction);
    store(material.sun, scene.light.color);
    store(material.ambient, scene.light.ambient);
    store(material.ground, scene.light.ground);
    material.mirror = command.mirrored ? -1.0f : 1.0f;
    material.lit = 1.0f;
    material.foliage = command.shader == assets::kShaderCutout ? 1.0f : 0.0f;
    return material;
}

void shade(const assets::MeshData& mesh, const Material& material, std::vector<std::uint32_t>& colors) {
    constexpr float kByte = 1.0f / 255.0f;
    const bool lit = material.lit != 0.0f;
    const bool foliage = material.foliage != 0.0f;
    const bool flat = lit && std::all_of(material.sun, material.sun + 3, [](float value) { return value == 0.0f; }) &&
                      std::equal(material.ambient, material.ambient + 3, material.ground);
    const float sky[3] = {material.ambient[0] - material.ground[0], material.ambient[1] - material.ground[1], material.ambient[2] - material.ground[2]};
    colors.resize(mesh.vertices.size());
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        const assets::Vertex& vertex = mesh.vertices[i];
        float r = vertex.color[0] * kByte * material.tint[0], g = vertex.color[1] * kByte * material.tint[1];
        float b = vertex.color[2] * kByte * material.tint[2], a = vertex.color[3] * kByte * material.tint[3];
        if (flat) {
            r *= material.ambient[0], g *= material.ambient[1], b *= material.ambient[2];
        } else if (lit) {
            const float nx = vertex.normal[0], ny = vertex.normal[1], nz = vertex.normal[2];
            const auto& rows = material.rows;
            const float x = __fipr(rows[0][0], rows[0][1], rows[0][2], 0.0f, nx, ny, nz, 0.0f);
            const float y = __fipr(rows[1][0], rows[1][1], rows[1][2], 0.0f, nx, ny, nz, 0.0f) * material.mirror;
            const float z = __fipr(rows[2][0], rows[2][1], rows[2][2], 0.0f, nx, ny, nz, 0.0f);
            const float inverse = __frsqrt(std::max(__fipr_magnitude_sqr(x, y, z, 0.0f), 1e-12f));
            const float facing = __fipr(x, y, z, 0.0f, material.toward[0], material.toward[1], material.toward[2], 0.0f) * inverse;
            if (foliage) {
                const float direct = std::fabs(facing);
                r *= material.ambient[0] + material.sun[0] * direct;
                g *= material.ambient[1] + material.sun[1] * direct;
                b *= material.ambient[2] + material.sun[2] * direct;
            } else {
                const float direct = std::max(facing + 0.2f, 0.0f) * 0.8333f;
                const float up = y * inverse * 0.5f + 0.5f;
                r *= material.ground[0] + sky[0] * up + material.sun[0] * direct;
                g *= material.ground[1] + sky[1] * up + material.sun[1] * direct;
                b *= material.ground[2] + sky[2] * up + material.sun[2] * direct;
            }
        }
        colors[i] = packed(r, g, b, a);
    }
}

}
