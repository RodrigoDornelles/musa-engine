#pragma once

#include <vector>

#include "musa-engine/backend/assets/library.hpp"
#include "musa-engine/common/math/mat4.hpp"

namespace musa::graphics {

struct DrawCommand {
    assets::MeshId mesh = 0;
    assets::TextureId texture = 0;
    math::Mat4 model;
    math::Vec4 tint{1, 1, 1, 1};
    assets::ShaderId shader = 0;
    std::uint32_t transient = 0;
    bool blend = false;
    bool mirrored = false;
    float specular = 0.0f;
    assets::TextureId matcap = 0;
    float distance = -1.0f;
};

struct CameraState {
    math::Vec3 eye{0, 2, -6};
    math::Vec3 target{0, 0, 0};
    math::Vec3 up{0, 1, 0};
    float fov_y = 1.0471975512f;
    float near_plane = 0.1f;
    float far_plane = 320.0f;
};

struct TerrainState {
    float amplitude = 0.0f;
    float frequency = 0.0f;
    float phase_a = 0.0f;
    float phase_b = 0.0f;
    float phase_c = 0.0f;
};

struct Light {
    math::Vec3 direction{-0.4f, -1.0f, -0.3f};
    math::Vec3 color{1.0f, 1.0f, 1.0f};
    math::Vec3 ambient{0.25f, 0.25f, 0.3f};
    math::Vec3 ground{0.25f, 0.25f, 0.3f};
};

struct Fog {
    math::Vec3 color{0.55f, 0.75f, 0.95f};
    float start = 1.0e9f;
    float end = 2.0e9f;
};

struct Scene {
    CameraState camera;
    Light light;
    Fog fog;
    math::Vec4 clear{0.05f, 0.08f, 0.14f, 1.0f};
    float time = 0.0f;
    int width = 640;
    int height = 480;
    mutable unsigned instances = 0;
    mutable unsigned impostors = 0;
    TerrainState terrain;
    math::Vec3 wind;
    std::vector<DrawCommand> commands;
    std::vector<assets::MeshData> transients;
    std::vector<assets::MeshData> spare;

    assets::MeshData borrow() {
        if (spare.empty()) return {};
        assets::MeshData mesh = std::move(spare.back());
        spare.pop_back();
        return mesh;
    }

    void give_back(assets::MeshData&& mesh) {
        mesh.vertices.clear();
        mesh.indices.clear();
        spare.push_back(std::move(mesh));
    }

    void recycle() {
        for (auto mesh = transients.rbegin(); mesh != transients.rend(); ++mesh) give_back(std::move(*mesh));
        transients.clear();
    }
};

}
