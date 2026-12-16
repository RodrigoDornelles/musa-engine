#pragma once

#include "musa-engine/backend/render/scene/scene.hpp"
#include "musa-engine/domain/world/wind.hpp"

namespace musa::world {

struct EmitterSettings {
    unsigned count = 64;
    std::uint64_t seed = 1;
    math::Vec3 box{100, 30, 100};
    math::Vec3 velocity{0, 0, 0};
    math::Vec3 spread{0, 0, 0};
    math::Vec4 color{1, 1, 1, 1};
    float size = 0.2f;
    float size_spread = 0.4f;
    float stretch = 0.0f;
    float sway = 0.0f;
    float sway_rate = 2.0f;
    float spin = 0.0f;
    float tumble = 0.0f;
    bool grounded = false;
    float ahead = 0.3f;
    int wind = -1;
    unsigned per_vortex = 0;
    float rise = 0.35f;
    float twist = 5.0f;
    float spin_rate = 2.5f;
    float range = 120.0f;
    assets::ShaderId shader = 0;
    assets::TextureId texture = 0;
};

void emit_particles(const EmitterSettings& settings, const Wind* wind, const render::CameraState& camera, double time, render::Scene& scene);

}
