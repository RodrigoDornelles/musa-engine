#pragma once

#include <optional>
#include <vector>

#include "musa-engine/render/scene.hpp"
#include "musa-engine/world/shape.hpp"

namespace musa::world {

struct Kind {
    assets::MeshId mesh = 0;
    assets::TextureId texture = 0;
    Shape shape;
    float weight = 1.0f;
    float min_scale = 1.0f;
    float max_scale = 1.0f;
};

struct Instance {
    unsigned kind = 0;
    math::Vec3 position;
    float yaw = 0.0f;
    float scale = 1.0f;
};

struct Hit {
    Instance instance;
    math::Vec3 push;
    float depth = 0.0f;
};

struct Clearing {
    math::Vec3 center;
    float radius = 0.0f;
};

struct ScatterSettings {
    std::uint64_t seed = 1;
    float cell = 10.0f;
    float density = 0.5f;
    unsigned per_cell = 1;
    unsigned layer = 0;
    unsigned bands = 5;
    float tightness = 0.85f;
    float altitude_low = 0.0f;
    float altitude_high = 0.0f;
};

class Scatter {
public:
    ScatterSettings settings;

    unsigned add_kind(Kind kind);
    void add_clearing(Clearing clearing) { clearings_.push_back(clearing); }
    std::size_t kind_count() const { return kinds_.size(); }
    const Kind& kind(unsigned index) const { return kinds_[index]; }

    std::optional<Instance> generate(std::int64_t cell_x, std::int64_t cell_z, unsigned slot) const;
    void draw(const render::CameraState& camera, float range, float cone_cosine, std::vector<render::DrawCommand>& out) const;
    std::optional<Hit> hit(math::Vec3 center, float radius) const;

private:
    std::vector<Kind> kinds_;
    std::vector<Clearing> clearings_;
    float total_weight_ = 0.0f;
    float max_reach_ = 0.0f;
};

}
