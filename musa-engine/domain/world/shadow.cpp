#include "musa-engine/domain/world/shadow.hpp"

#include <algorithm>
#include <cmath>

#include "musa-engine/common/math/trig.hpp"

namespace musa::world {

using math::Vec3;
using math::Vec4;

namespace {

constexpr float kMinDrop = 0.12f;
constexpr float kMaxStretch = 3.5f;
constexpr int kSegments = 12;
constexpr float kInner = 0.7f;
constexpr float kMid = 0.4f;

struct Ring {
    float cos[kSegments], sin[kSegments];
    Ring() {
        for (int i = 0; i < kSegments; ++i) {
            const float angle = static_cast<float>(i) / static_cast<float>(kSegments) * math::kTau;
            cos[i] = math::cos(angle);
            sin[i] = math::sin(angle);
        }
    }
};

float luma(Vec3 c) { return 0.3f * c.x() + 0.55f * c.y() + 0.15f * c.z(); }

}

ShadowBatch::ShadowBatch(const Terrain* terrain, const graphics::Light& light, Vec3 eye) : terrain_(terrain), eye_(eye) {
    direction_ = light.direction;
    if (direction_.y() > -kMinDrop) {
        direction_ = math::normalized(Vec3{direction_.x(), -kMinDrop, direction_.z()});
    }
    const float horizontal = __builtin_sqrtf(direction_.x() * direction_.x() + direction_.z() * direction_.z());
    if (horizontal > 1e-4f) {
        along_x_ = direction_.x() / horizontal;
        along_z_ = direction_.z() / horizontal;
    }
    cotangent_ = std::min(horizontal / -direction_.y(), kMaxStretch);
    const float sun = luma(light.color), sky = luma(light.ambient);
    strength_ = sun / std::max(sun + sky, 1e-3f);
    tint_ = Vec4{light.ambient.x() * 0.3f, light.ambient.y() * 0.3f, light.ambient.z() * 0.3f, 1.0f};
    blank_ = assets::make_vertex(Vec3{0, 0, 0}, Vec3{0, 1, 0}, 0.0f, 0.0f, tint_);
}

void ShadowBatch::push(Vec3 position, float alpha) {
    assets::Vertex vertex = blank_;
    vertex.position[0] = position.x();
    vertex.position[1] = position.y();
    vertex.position[2] = position.z();
    vertex.color[3] = static_cast<std::uint8_t>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
    mesh_.vertices.push_back(vertex);
}

float ShadowBatch::length_of(float height) const { return height * cotangent_; }

float ShadowBatch::ground_at(float x, float z, float lift_distance) const {
    const float base = terrain_ ? terrain_->height(x, z) : 0.0f;
    return base + lift_base_ + lift_distance * lift_slope_;
}

Vec3 ShadowBatch::project(Vec3 point) const {
    Vec3 hit = point;
    for (int i = 0; i < 3; ++i) {
        const float ground = terrain_ ? terrain_->height(hit.x(), hit.z()) : 0.0f;
        const float t = (point.y() - ground) / -direction_.y();
        hit = point + direction_ * t;
    }
    const float ground = terrain_ ? terrain_->height(hit.x(), hit.z()) : 0.0f;
    return Vec3{hit.x(), ground, hit.z()};
}

std::uint16_t ShadowBatch::vertex(float x, float z, float alpha, float distance) {
    const float y = ground_at(x, z, distance);
    push(Vec3{x, y, z}, alpha);
    return static_cast<std::uint16_t>(mesh_.vertices.size() - 1);
}

void ShadowBatch::ellipse(Vec3 centre, float half_along, float half_across, float alpha, float shoulder) {
    const float distance = math::length(centre - eye_);
    const float ax = along_x_, az = along_z_;
    const float cx = -az, cz = ax;
    const std::uint16_t middle = vertex(centre.x(), centre.z(), alpha, distance);
    std::uint16_t mid[kSegments], inner[kSegments], outer[kSegments];
    static const Ring ring_table;
    for (int i = 0; i < kSegments; ++i) {
        const float u = ring_table.cos[i], v = ring_table.sin[i];
        for (int ring = 0; ring < 3; ++ring) {
            const float scale = ring == 0 ? kMid : (ring == 1 ? kInner : 1.0f);
            const float along = u * half_along * scale, across = v * half_across * scale;
            const std::uint16_t index = vertex(centre.x() + ax * along + cx * across, centre.z() + az * along + cz * across, ring == 2 ? 0.0f : ring == 1 ? alpha * shoulder : alpha, distance);
            (ring == 0 ? mid : (ring == 1 ? inner : outer))[i] = index;
        }
    }
    for (int i = 0; i < kSegments; ++i) {
        const int j = (i + 1) % kSegments;
        for (std::uint16_t k : {middle, mid[i], mid[j], mid[i], inner[i], inner[j], mid[i], inner[j], mid[j], inner[i], outer[i], outer[j], inner[i], outer[j], inner[j]}) mesh_.indices.push_back(k);
    }
}

void ShadowBatch::blob(Vec3 ground, float radius, float alpha) {
    if (full() || alpha <= 0.01f) return;
    ellipse(ground, radius * (1.0f + cotangent_ * 0.35f), radius, alpha);
}

void ShadowBatch::contact(Vec3 ground, float radius, float alpha) {
    if (full() || alpha <= 0.01f) return;
    tint_ = Vec4{0.0f, 0.0f, 0.0f, 1.0f};
    blank_ = assets::make_vertex(Vec3{0, 0, 0}, Vec3{0, 1, 0}, 0.0f, 0.0f, tint_);
    ellipse(ground, radius, radius, alpha, 0.55f);
}

void ShadowBatch::caster(Vec3 base, float height, float canopy, float trunk, float alpha) {
    if (full() || alpha <= 0.01f) return;
    const float length = length_of(height);
    const float distance = math::length(base - eye_);
    const float centre = length * 0.68f;
    const float half = length * 0.32f + canopy;
    ellipse(Vec3{base.x() + along_x_ * centre, 0.0f, base.z() + along_z_ * centre}, half, canopy, alpha);
    const float reach = std::max(centre - half * 0.8f, 0.0f);
    if (height > canopy * 1.4f && reach > trunk * 2.0f) {
        const float cx = -along_z_ * trunk, cz = along_x_ * trunk;
        const std::uint16_t a = vertex(base.x() + cx, base.z() + cz, alpha, distance);
        const std::uint16_t b = vertex(base.x() - cx, base.z() - cz, alpha, distance);
        const std::uint16_t tip = vertex(base.x() + along_x_ * reach, base.z() + along_z_ * reach, 0.0f, distance);
        for (std::uint16_t k : {a, b, tip}) mesh_.indices.push_back(k);
    }
}

void ShadowBatch::silhouette(const assets::MeshData& mesh, const math::Mat4& model, float alpha) {
    if (mesh.vertices.size() > 2000 || alpha <= 0.01f) return;
    const std::size_t first = mesh_.vertices.size();
    for (const assets::Vertex& source : mesh.vertices) {
        const Vec3 ground = project(model.transform_point(assets::position_of(source)));
        push(Vec3{ground.x(), ground.y() + 0.22f + math::length(ground - eye_) * 0.003f, ground.z()}, alpha);
    }
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const assets::Vertex& a = mesh_.vertices[first + mesh.indices[i]];
        const assets::Vertex& b = mesh_.vertices[first + mesh.indices[i + 1]];
        const assets::Vertex& c = mesh_.vertices[first + mesh.indices[i + 2]];
        const float area = (b.position[0] - a.position[0]) * (c.position[2] - a.position[2]) - (c.position[0] - a.position[0]) * (b.position[2] - a.position[2]);
        if (area >= 0.0f) continue;
        for (std::size_t k = 0; k < 3; ++k) mesh_.indices.push_back(static_cast<std::uint16_t>(first + mesh.indices[i + k]));
    }
}

void ShadowBatch::flush(graphics::Scene& scene) {
    if (mesh_.indices.empty()) return scene.give_back(std::move(mesh_));
    scene.transients.push_back(std::move(mesh_));
    mesh_ = {};
    graphics::DrawCommand command;
    command.transient = static_cast<std::uint32_t>(scene.transients.size());
    command.shader = assets::kShaderShadow;
    command.blend = true;
    scene.commands.push_back(command);
}

}
