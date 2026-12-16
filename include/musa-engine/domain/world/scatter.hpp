#pragma once

#include <array>
#include <optional>
#include <vector>

#include "musa-engine/backend/render/scene/scene.hpp"
#include "musa-engine/domain/world/terrain.hpp"
#include "musa-engine/domain/world/shape.hpp"

namespace musa::world {

struct Kind {
    assets::MeshId mesh = 0;
    std::array<assets::MeshId, 2> far_mesh{};
    assets::MeshId billboard = 0;
    assets::TextureId billboard_texture = 0;
    unsigned row = 0;
    std::vector<float> silhouette;
    std::vector<assets::Vertex> templates;
    float billboard_height = 0.0f;
    float billboard_aspect = 1.0f;
    float shadow_height = 0.0f;
    float shadow_canopy = 0.0f;
    float shadow_trunk = 0.0f;
    assets::ShaderId shader = 0;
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
    float pitch = 0.0f;
    float roll = 0.0f;
    float scale = 1.0f;
};

struct Hit {
    Instance instance;
    math::Vec3 push;
    float depth = 0.0f;
};

inline constexpr int kImpostorViews = 16;
inline constexpr int kImpostorCell = 256;
inline constexpr unsigned kImpostorRows = 8;

void build_impostor_templates(Kind& kind);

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
    float lod_near = 0.0f;
    float lod_far = 0.0f;
    float jitter = 1.0f;
    bool impostor = false;
    float spacing = 0.0f;
    float band = 0.0f;
    float tilt = 0.0f;
    float trunk = 0.0f;
    float core = 0.0f;
    float core_density = 1.0f;
    float flat_band = 0.0f;
    float flat_cosine = -2.0f;
    float shadow = 0.0f;
    float shadow_range = 0.0f;
};

class Scatter {
public:
    ScatterSettings settings;
    const Terrain* ground = nullptr;
    assets::TextureId atlas = 0;
    unsigned atlas_rows = 0;
    render::Light baked_light;
    bool baked = false;

    unsigned add_kind(Kind kind);
    void add_clearing(Clearing clearing) {
        clearings_.push_back(clearing);
        invalidate();
    }
    void invalidate() { ++epoch_; }
    void update_kind(unsigned index, Kind kind);
    std::size_t kind_count() const { return kinds_.size(); }
    const Kind& kind(unsigned index) const { return kinds_[index]; }

    std::optional<Instance> generate(std::int64_t cell_x, std::int64_t cell_z, unsigned slot) const;
    void draw(float range, float cone_cosine, float inner, render::Scene& scene) const;
    std::optional<Hit> hit(math::Vec3 center, float radius) const;

private:
    struct Memo {
        std::int64_t cell_x = 0;
        std::int64_t cell_z = 0;
        unsigned slot = 0;
        std::uint64_t epoch = 0;
        std::optional<Instance> instance;
    };

    std::optional<Instance> compute_raw(std::int64_t cell_x, std::int64_t cell_z, unsigned slot, float& priority) const;
    std::optional<Instance> compute(std::int64_t cell_x, std::int64_t cell_z, unsigned slot) const;

    mutable std::vector<Memo> memo_;
    std::uint64_t epoch_ = 1;
    std::vector<Kind> kinds_;
    std::vector<Clearing> clearings_;
    float total_weight_ = 0.0f;
    float max_reach_ = 0.0f;
    float max_tall_ = 0.0f;
};

}
