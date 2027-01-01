#pragma once

#include <cstdint>
#include <vector>

#include "musa-engine/backend/assets/mesh.hpp"
#include "musa-engine/backend/graphics/scene.hpp"

namespace musa::graphics::dreamcast {

struct Material {
    float rows[3][3];
    float tint[4];
    float toward[3];
    float sun[3];
    float ambient[3];
    float ground[3];
    float mirror;
    float lit;
    float foliage;
};

std::uint32_t packed(float r, float g, float b, float a);
std::uint32_t fogged(std::uint32_t argb, float keep);
Material material_of(const Scene& scene, const DrawCommand& command);
void shade(const assets::MeshData& mesh, const Material& material, std::vector<std::uint32_t>& colors);

}
