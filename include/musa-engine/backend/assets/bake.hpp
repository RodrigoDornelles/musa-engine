#pragma once

#include "musa-engine/backend/assets/mesh.hpp"
#include <vector>

#include "musa-engine/backend/assets/pixel.hpp"

namespace musa::assets {

struct BakeLight {
    math::Vec3 toward{0, 1, 0};
    math::Vec3 color{1, 1, 1};
    math::Vec3 ambient{0, 0, 0};
    math::Vec3 ground{0, 0, 0};
    bool lit = false;
};

inline constexpr int kSilhouetteLevels = 16;

struct Impostor {
    TextureData texture;
    float width = 0.0f;
    float height = 0.0f;
    std::vector<float> silhouette;
};

Impostor bake_impostor(const MeshData& mesh, int size, const BakeLight& light, float frame_width = 0.0f);
Impostor bake_views(const MeshData& mesh, int size, int views, const BakeLight& light);
MeshData build_billboard_quad(float width, float height);

}
