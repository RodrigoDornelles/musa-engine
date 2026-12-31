#pragma once

#include "musa-engine/backend/assets/mesh.hpp"
#include "musa-engine/common/math/mat4.hpp"
#include "musa-engine/common/math/vec.hpp"
#include "musa-engine/backend/render/scene/scene.hpp"
#include "musa-engine/domain/world/terrain.hpp"

namespace musa::world {

class ShadowBatch {
public:
    void contact(math::Vec3 ground, float radius, float alpha);
    void set_lift(float base, float per_meter) { lift_base_ = base, lift_slope_ = per_meter; }
    ShadowBatch(const Terrain* terrain, const render::Light& light, math::Vec3 eye);

    math::Vec3 project(math::Vec3 point) const;
    void caster(math::Vec3 base, float height, float canopy, float trunk, float alpha);
    void blob(math::Vec3 ground, float radius, float alpha);
    void silhouette(const assets::MeshData& mesh, const math::Mat4& model, float alpha);
    float length_of(float height) const;
    bool full() const { return mesh_.vertices.size() > 64000; }
    bool empty() const { return mesh_.indices.empty(); }
    float strength() const { return strength_; }
    void reuse(assets::MeshData&& buffer) { mesh_ = std::move(buffer); }
    void flush(render::Scene& scene);

private:
    float ground_at(float x, float z, float lift_distance) const;
    float lift_base_ = 0.22f;
    float lift_slope_ = 0.003f;
    void push(math::Vec3 position, float alpha);
    void ellipse(math::Vec3 centre, float half_along, float half_across, float alpha, float shoulder = 1.0f);
    std::uint16_t vertex(float x, float z, float alpha, float distance);

    const Terrain* terrain_;
    math::Vec3 eye_;
    math::Vec3 direction_;
    float along_x_ = 0.0f, along_z_ = 1.0f;
    float cotangent_ = 0.0f;
    float strength_ = 0.0f;
    math::Vec4 tint_;
    assets::Vertex blank_;
    assets::MeshData mesh_;
};

}
