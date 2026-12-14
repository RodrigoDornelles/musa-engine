#include "musa-engine/world/scatter.hpp"

#include <cmath>

#include "musa-engine/math/random.hpp"
#include "musa-engine/math/trig.hpp"

namespace musa::world {

using math::Mat4;
using math::Random;
using math::Vec3;

namespace {

math::Vec3 rotate_yaw(Vec3 v, float yaw) {
    const float c = math::cos(yaw), s = math::sin(yaw);
    return {c * v.x() + s * v.z(), v.y(), -s * v.x() + c * v.z()};
}

}

unsigned Scatter::add_kind(Kind kind) {
    total_weight_ += kind.weight;
    max_reach_ = std::max(max_reach_, kind.shape.reach * kind.max_scale);
    kinds_.push_back(kind);
    return static_cast<unsigned>(kinds_.size() - 1);
}

std::optional<Instance> Scatter::generate(std::int64_t cell_x, std::int64_t cell_z, unsigned slot) const {
    if (kinds_.empty() || total_weight_ <= 0.0f) return std::nullopt;
    const std::uint64_t h = Random::hash64(Random::hash64(settings.seed, static_cast<std::uint64_t>(cell_x)), Random::hash64(static_cast<std::uint64_t>(cell_z), slot));
    const auto draw = [h](std::uint64_t n) { return Random::to_unit(Random::hash64(h, n)); };

    if (draw(0) >= settings.density) return std::nullopt;
    Instance instance;
    instance.position = Vec3{(static_cast<float>(cell_x) + draw(1)) * settings.cell,
                             settings.altitude_low + (settings.altitude_high - settings.altitude_low) * draw(6),
                             (static_cast<float>(cell_z) + draw(2)) * settings.cell};
    for (const Clearing& clearing : clearings_) {
        const float dx = instance.position.x() - clearing.center.x();
        const float dz = instance.position.z() - clearing.center.z();
        if (dx * dx + dz * dz < clearing.radius * clearing.radius) return std::nullopt;
    }

    float pick = draw(3) * total_weight_;
    for (unsigned k = 0; k < kinds_.size(); ++k) {
        if (pick < kinds_[k].weight || k + 1 == kinds_.size()) {
            instance.kind = k;
            break;
        }
        pick -= kinds_[k].weight;
    }
    const Kind& kind = kinds_[instance.kind];
    instance.scale = kind.min_scale + (kind.max_scale - kind.min_scale) * draw(4);
    instance.yaw = draw(5) * math::kTau;
    return instance;
}

void Scatter::draw(const render::CameraState& camera, float range, float cone_cosine, std::vector<render::DrawCommand>& out) const {
    if (kinds_.empty()) return;
    const Vec3 forward = math::normalized(camera.target - camera.eye);
    const auto lo_x = static_cast<std::int64_t>(std::floor((camera.eye.x() - range) / settings.cell));
    const auto hi_x = static_cast<std::int64_t>(std::floor((camera.eye.x() + range) / settings.cell));
    const auto lo_z = static_cast<std::int64_t>(std::floor((camera.eye.z() - range) / settings.cell));
    const auto hi_z = static_cast<std::int64_t>(std::floor((camera.eye.z() + range) / settings.cell));

    for (std::int64_t cz = lo_z; cz <= hi_z; ++cz) {
        for (std::int64_t cx = lo_x; cx <= hi_x; ++cx) {
            for (unsigned slot = 0; slot < settings.per_cell; ++slot) {
                const auto instance = generate(cx, cz, slot);
                if (!instance) continue;
                const Kind& kind = kinds_[instance->kind];
                const Vec3 offset = instance->position - camera.eye;
                const float distance = math::length(offset);
                const float bound = kind.shape.reach * instance->scale + 2.0f;
                if (distance > range + bound) continue;
                if (distance > bound && math::dot(offset, forward) < cone_cosine * distance - bound) continue;

                render::DrawCommand command;
                command.mesh = kind.mesh;
                command.texture = kind.texture;
                command.model = Mat4::translation(instance->position) * Mat4::rotation_y(instance->yaw) *
                                Mat4::scaling(Vec3{instance->scale, instance->scale, instance->scale});
                out.push_back(command);
            }
        }
    }
}

std::optional<Hit> Scatter::hit(Vec3 center, float radius) const {
    if (kinds_.empty()) return std::nullopt;
    const float span = max_reach_ + radius;
    const auto lo_x = static_cast<std::int64_t>(std::floor((center.x() - span) / settings.cell));
    const auto hi_x = static_cast<std::int64_t>(std::floor((center.x() + span) / settings.cell));
    const auto lo_z = static_cast<std::int64_t>(std::floor((center.z() - span) / settings.cell));
    const auto hi_z = static_cast<std::int64_t>(std::floor((center.z() + span) / settings.cell));

    std::optional<Hit> best;
    for (std::int64_t cz = lo_z; cz <= hi_z; ++cz) {
        for (std::int64_t cx = lo_x; cx <= hi_x; ++cx) {
            for (unsigned slot = 0; slot < settings.per_cell; ++slot) {
                const auto instance = generate(cx, cz, slot);
                if (!instance) continue;
                const Kind& kind = kinds_[instance->kind];
                const float dx = center.x() - instance->position.x(), dz = center.z() - instance->position.z();
                const float near = kind.shape.reach * instance->scale + radius;
                if (dx * dx + dz * dz > near * near) continue;

                for (unsigned i = 0; i < kind.shape.count; ++i) {
                    const Sphere& local = kind.shape.spheres[i];
                    const Vec3 world = instance->position + rotate_yaw(local.center * instance->scale, instance->yaw);
                    const Vec3 away = center - world;
                    const float reach = local.radius * instance->scale + radius;
                    const float distance_squared = math::length_squared(away);
                    if (distance_squared >= reach * reach) continue;
                    const float distance = __builtin_sqrtf(distance_squared);
                    const float depth = reach - distance;
                    if (best && best->depth >= depth) continue;
                    const Vec3 direction = distance > 1e-5f ? away * (1.0f / distance) : Vec3{0, 0, -1};
                    best = Hit{*instance, direction * depth, depth};
                }
            }
        }
    }
    return best;
}

}
