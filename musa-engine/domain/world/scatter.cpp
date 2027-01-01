#include "musa-engine/domain/world/scatter.hpp"

#include <algorithm>
#include <cmath>

#include "musa-engine/backend/assets/bake.hpp"
#include "musa-engine/common/math/random.hpp"
#include "musa-engine/common/math/trig.hpp"
#include "musa-engine/domain/world/shadow.hpp"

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

void build_impostor_templates(Kind& kind) {
    constexpr int kLevels = assets::kSilhouetteLevels;
    kind.templates.clear();
    const math::Vec4 packed{kind.billboard_aspect * 0.25f, 0.0f, 0.0f, kind.billboard_height / 64.0f};
    for (int view = 0; view < kImpostorViews; ++view) {
        const float* sil = kind.silhouette.data() + static_cast<std::size_t>(view) * kLevels * 2;
        for (int level = 0; level < kLevels; ++level) {
            const float t = static_cast<float>(level) / static_cast<float>(kLevels - 1);
            const float inset = 1.0f / static_cast<float>(kImpostorCell);
            const float v = (static_cast<float>(kind.row) + std::clamp(1.0f - t, inset, 1.0f - inset)) / static_cast<float>(kImpostorRows);
            for (int side = 0; side < 2; ++side) {
                const float x = sil[level * 2 + side];
                const float u = (static_cast<float>(view) + std::clamp((x + 1.0f) * 0.5f, inset, 1.0f - inset)) / static_cast<float>(kImpostorViews);
                kind.templates.push_back(assets::make_vertex(Vec3{0, 0, 0}, {x, t, 0.5f}, u, v, packed));
            }
        }
    }
}

namespace {

constexpr float kGroundSink = 0.4f;
constexpr float kAheadCosine = 0.92f;
constexpr float kAsideMin = 14.0f;
constexpr float kAheadBoost = 1.25f;

float fast_angle(float x, float z) {
    const float ax = std::fabs(x), az = std::fabs(z);
    const float hi = std::max(ax, az), lo = std::min(ax, az);
    if (hi < 1e-6f) return 0.0f;
    const float r = lo / hi;
    float a = r * (0.7853981f + 0.273f * (1.0f - r));
    if (az < ax) a = 1.5707963f - a;
    if (z < 0.0f) a = 3.1415927f - a;
    return x < 0.0f ? -a : a;
}

}

unsigned Scatter::add_kind(Kind kind) {
    total_weight_ += kind.weight;
    max_reach_ = std::max(max_reach_, kind.shape.reach * kind.max_scale);
    max_tall_ = std::max(max_tall_, std::max(kind.billboard_height, kind.shadow_height) * kind.max_scale);
    kinds_.push_back(kind);
    invalidate();
    return static_cast<unsigned>(kinds_.size() - 1);
}

void Scatter::update_kind(unsigned index, Kind kind) {
    kinds_[index] = std::move(kind);
    max_reach_ = 0.0f;
    max_tall_ = 0.0f;
    for (const Kind& k : kinds_) {
        max_reach_ = std::max(max_reach_, k.shape.reach * k.max_scale);
        max_tall_ = std::max(max_tall_, std::max(k.billboard_height, k.shadow_height) * k.max_scale);
    }
    invalidate();
}

std::optional<Instance> Scatter::generate(std::int64_t cell_x, std::int64_t cell_z, unsigned slot) const {
    constexpr std::size_t kMemoSize = 16384;
    if (memo_.empty()) memo_.resize(kMemoSize);
    const auto index = static_cast<std::size_t>((static_cast<std::uint64_t>(cell_x) * 73856093u ^ static_cast<std::uint64_t>(cell_z) * 19349663u ^ slot * 83492791u) & (kMemoSize - 1));
    Memo& entry = memo_[index];
    if (entry.epoch == epoch_ && entry.cell_x == cell_x && entry.cell_z == cell_z && entry.slot == slot) return entry.instance;
    entry = Memo{cell_x, cell_z, slot, epoch_, compute(cell_x, cell_z, slot)};
    return entry.instance;
}

std::optional<Instance> Scatter::compute(std::int64_t cell_x, std::int64_t cell_z, unsigned slot) const {
    float priority = 0.0f;
    auto mine = compute_raw(cell_x, cell_z, slot, priority);
    if (!mine || settings.spacing <= 0.0f) return mine;
    const float mine_reach = kinds_[mine->kind].shape.reach * mine->scale;
    for (std::int64_t dz = -1; dz <= 1; ++dz) {
        for (std::int64_t dx = -1; dx <= 1; ++dx) {
            for (unsigned other_slot = 0; other_slot < settings.per_cell; ++other_slot) {
                if (dx == 0 && dz == 0 && other_slot == slot) continue;
                float other_priority = 0.0f;
                const auto other = compute_raw(cell_x + dx, cell_z + dz, other_slot, other_priority);
                if (!other || other_priority < priority || (other_priority == priority && (dx < 0 || (dx == 0 && dz < 0)))) continue;
                const float gap = settings.spacing * (mine_reach + kinds_[other->kind].shape.reach * other->scale);
                const float ex = mine->position.x() - other->position.x(), ez = mine->position.z() - other->position.z();
                if (ex * ex + ez * ez < gap * gap) return std::nullopt;
            }
        }
    }
    return mine;
}

std::optional<Instance> Scatter::compute_raw(std::int64_t cell_x, std::int64_t cell_z, unsigned slot, float& priority) const {
    if (kinds_.empty() || total_weight_ <= 0.0f) return std::nullopt;
    const std::uint64_t h = Random::hash64(Random::hash64(settings.seed, static_cast<std::uint64_t>(cell_x)), Random::hash64(static_cast<std::uint64_t>(cell_z), slot));
    const auto draw = [h](std::uint64_t n) { return Random::to_unit(Random::hash64(h, n)); };

    if (draw(0) >= settings.density) return std::nullopt;
    priority = draw(7);
    Instance instance;
    const float spread = settings.jitter;
    instance.position = Vec3{(static_cast<float>(cell_x) + 0.5f + (draw(1) - 0.5f) * spread) * settings.cell,
                             settings.altitude_low + (settings.altitude_high - settings.altitude_low) * draw(6),
                             (static_cast<float>(cell_z) + 0.5f + (draw(2) - 0.5f) * spread) * settings.cell};
    if (ground && settings.altitude_high <= 0.0f) instance.position = instance.position + Vec3{0.0f, ground->height(instance.position.x(), instance.position.z()) - kGroundSink, 0.0f};
    if (std::fabs(instance.position.x()) < settings.band) return std::nullopt;
    if (std::fabs(instance.position.x()) < settings.core && draw(10) >= settings.core_density) return std::nullopt;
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
    instance.pitch = (draw(8) - 0.5f) * 2.0f * settings.tilt;
    instance.roll = (draw(9) - 0.5f) * 2.0f * settings.tilt;
    return instance;
}

void Scatter::draw(float range, float cone_cosine, float inner, graphics::Scene& scene) const {
    if (kinds_.empty()) return;
    const graphics::CameraState& camera = scene.camera;
    std::vector<graphics::DrawCommand>& out = scene.commands;
    assets::MeshData batch = scene.borrow();
    const Vec3 forward = math::normalized(camera.target - camera.eye);
    const auto lo_x = static_cast<std::int64_t>(std::floor((camera.eye.x() - range) / settings.cell));
    const auto hi_x = static_cast<std::int64_t>(std::floor((camera.eye.x() + range) / settings.cell));
    const auto lo_z = static_cast<std::int64_t>(std::floor((camera.eye.z() - range) / settings.cell));
    const auto hi_z = static_cast<std::int64_t>(std::floor((camera.eye.z() + range) / settings.cell));

    ShadowBatch shadows{ground, scene.light, camera.eye};
    shadows.reuse(scene.borrow());
    const bool shading = settings.shadow > 0.0f && settings.shadow_range > 0.0f;
    const float shadow_alpha = settings.shadow * shadows.strength();
    const bool floating = settings.altitude_high > 0.0f;
    const float cell_bound = settings.cell * 0.75f + 4.0f + (shading ? shadows.length_of(max_tall_) : 0.0f);
    for (std::int64_t cz = lo_z; cz <= hi_z; ++cz) {
        for (std::int64_t cx = lo_x; cx <= hi_x; ++cx) {
            const Vec3 middle{(static_cast<float>(cx) + 0.5f) * settings.cell, camera.eye.y(), (static_cast<float>(cz) + 0.5f) * settings.cell};
            const Vec3 away = middle - camera.eye;
            const float reach = cell_bound + max_reach_ + max_tall_;
            const float gap = math::length(away);
            if (gap > reach && math::dot(away, forward) < cone_cosine * gap - reach) continue;
            for (unsigned slot = 0; slot < settings.per_cell; ++slot) {
                const auto instance = generate(cx, cz, slot);
                if (!instance) continue;
                const Kind& kind = kinds_[instance->kind];
                const Vec3 offset = instance->position - camera.eye;
                const float distance = math::length(offset);
                const float bound = kind.shape.reach * instance->scale + kind.billboard_height * instance->scale + 2.0f;
                const float reach = shading ? bound + shadows.length_of(kind.shadow_height * instance->scale) + kind.shadow_canopy * instance->scale : bound;
                if (shading && distance < settings.shadow_range + reach && !(distance > reach && math::dot(offset, forward) < cone_cosine * distance - reach)) {
                    const float fade = std::clamp((settings.shadow_range - distance) / (settings.shadow_range * 0.35f), 0.0f, 1.0f);
                    if (floating) {
                        shadows.blob(shadows.project(instance->position), kind.shadow_canopy * instance->scale, shadow_alpha * fade);
                    } else {
                        shadows.caster(instance->position, kind.shadow_height * instance->scale, kind.shadow_canopy * instance->scale, kind.shadow_trunk * instance->scale, shadow_alpha * fade);
                    }
                }
                if (distance > range + bound || distance < inner) continue;
                if (distance > bound && math::dot(offset, forward) < cone_cosine * distance - bound) continue;

                ++scene.instances;
                graphics::DrawCommand command;
                const Vec3 scale{instance->scale, instance->scale, instance->scale};
                const bool ahead = distance > 1e-3f && math::dot(offset, forward) > kAheadCosine * distance;
                const float lod_far = ahead ? settings.lod_far * kAheadBoost : settings.lod_far;
                const bool lateral = settings.flat_band > 0.0f && std::fabs(instance->position.x()) > settings.flat_band;
                const bool aside = distance > kAsideMin && math::dot(offset, forward) < settings.flat_cosine * distance;
                if (settings.lod_far > 0.0f && (distance > lod_far || lateral || aside) && kind.billboard_height > 0.0f) {
                    ++scene.impostors;
                    constexpr std::size_t kPerView = 2 * assets::kSilhouetteLevels;
                    if (batch.vertices.size() + kPerView > 65000) continue;
                    const Vec3 local = rotate_yaw(Vec3{-offset.x(), 0.0f, -offset.z()}, -instance->yaw);
                    const float angle = math::kPi - fast_angle(local.x(), local.z());
                    const int view = static_cast<int>(std::floor(angle / math::kTau * static_cast<float>(kImpostorViews) + 0.5f)) % kImpostorViews;
                    const auto first = static_cast<std::uint16_t>(batch.vertices.size());
                    const assets::Vertex* source = kind.templates.data() + static_cast<std::size_t>(view) * kPerView;
                    const auto scale_byte = static_cast<std::int8_t>(std::min(127.0f, instance->scale * 63.5f));
                    for (std::size_t i = 0; i < kPerView; ++i) {
                        assets::Vertex vertex = source[i];
                        vertex.position[0] = instance->position.x();
                        vertex.position[1] = instance->position.y();
                        vertex.position[2] = instance->position.z();
                        vertex.normal[2] = scale_byte;
                        batch.vertices.push_back(vertex);
                    }
                    for (int level = 0; level + 1 < assets::kSilhouetteLevels; ++level) {
                        const auto i = static_cast<std::uint16_t>(first + level * 2);
                        for (std::uint16_t k : {0, 1, 3, 0, 3, 2}) batch.indices.push_back(static_cast<std::uint16_t>(i + k));
                    }
                    continue;
                }
                assets::MeshId mesh = kind.mesh;
                command.mesh = mesh;
                command.texture = kind.texture;
                command.shader = kind.shader;
                command.model = Mat4::translation(instance->position) * Mat4::rotation_y(instance->yaw) * Mat4::rotation_x(instance->pitch) * Mat4::rotation_z(instance->roll) * Mat4::scaling(scale);
                out.push_back(command);
            }
        }
    }
    if (!batch.indices.empty() && atlas) {
        scene.transients.push_back(std::move(batch));
        graphics::DrawCommand command;
        command.transient = static_cast<std::uint32_t>(scene.transients.size());
        command.texture = atlas;
        command.shader = assets::kShaderBatchBillboard;
        command.distance = settings.lod_far * settings.lod_far;
        if (baked) {
            const graphics::Light& now = scene.light;
            for (int k = 0; k < 3; ++k) {
                const float then = baked_light.ambient[k] + baked_light.color[k] * 0.6f;
                command.tint.at(k) = then > 1e-3f ? std::clamp((now.ambient[k] + now.color[k] * 0.6f) / then, 0.25f, 2.5f) : 1.0f;
            }
        }
        out.push_back(command);
    } else {
        scene.give_back(std::move(batch));
    }
    shadows.flush(scene);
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
                    const Disc& local = kind.shape.discs[i];
                    const Vec3 column = instance->position + rotate_yaw(Vec3{local.center.x(), 0.0f, local.center.z()} * instance->scale, instance->yaw);
                    const float low = instance->position.y() + local.low * instance->scale;
                    const float high = instance->position.y() + local.high * instance->scale;
                    const Vec3 nearest{column.x(), std::clamp(center.y(), low, high), column.z()};
                    const Vec3 away = center - nearest;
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
