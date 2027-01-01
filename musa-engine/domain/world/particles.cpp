#include "musa-engine/domain/world/particles.hpp"

#include <cmath>

#include "musa-engine/common/math/random.hpp"
#include "musa-engine/common/math/trig.hpp"

namespace musa::world {

using math::Random;
using math::Vec3;
using math::Vec4;

namespace {

struct View {
    Vec3 eye, right, up;
};

View view_of(const graphics::CameraState& camera) {
    const Vec3 forward = math::normalized(camera.target - camera.eye);
    const Vec3 right = math::normalized(math::cross(forward, camera.up));
    return {camera.eye, right, math::cross(right, forward)};
}

void quad(assets::MeshData& mesh, Vec3 center, Vec3 right, Vec3 up, Vec4 color) {
    if (mesh.vertices.size() + 4 > assets::kMaxVertices) return;
    const auto first = static_cast<std::uint16_t>(mesh.vertices.size());
    const Vec3 corners[4] = {center - right - up, center + right - up, center + right + up, center - right + up};
    const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 4; ++i) mesh.vertices.push_back(assets::make_vertex(corners[i], {0, 1, 0}, uv[i][0], uv[i][1], color));
    for (std::uint16_t i : {0, 1, 2, 0, 2, 3}) mesh.indices.push_back(static_cast<std::uint16_t>(first + i));
}

void particle(assets::MeshData& mesh, const EmitterSettings& s, const View& view, Vec3 position, Vec3 velocity, float size, float angle, float alpha) {
    if (alpha <= 0.004f) return;
    Vec4 color = s.color;
    color = Vec4{color.x(), color.y(), color.z(), color.w() * alpha};
    if (s.stretch > 0.0f) {
        const float speed = math::length(velocity);
        if (speed < 1e-4f) return;
        const Vec3 along = velocity * (1.0f / speed);
        const Vec3 side = math::normalized(math::cross(along, position - view.eye)) * size;
        quad(mesh, position, along * (s.stretch * speed * 0.5f), side, color);
        return;
    }
    const float c = math::cos(angle), sn = math::sin(angle);
    const float flip = s.tumble > 0.0f ? 0.25f + 0.75f * std::fabs(math::cos(angle * s.tumble)) : 1.0f;
    quad(mesh, position, (view.right * c + view.up * sn) * (size * flip), (view.up * c - view.right * sn) * size, color);
}

void drift(const EmitterSettings& s, const graphics::CameraState& camera, const View& view, double time, assets::MeshData& mesh) {
    const Vec3 forward = math::normalized(camera.target - camera.eye);
    Vec3 center = camera.eye + Vec3{forward.x(), 0.0f, forward.z()} * (s.box.z() * s.ahead);
    if (s.grounded) center = Vec3{center.x(), s.box.y() * 0.5f, center.z()};

    for (unsigned i = 0; i < s.count; ++i) {
        const std::uint64_t h = Random::hash64(s.seed, i);
        const auto u = [h](std::uint64_t n) { return Random::to_unit(Random::hash64(h, n)); };
        const Vec3 velocity = s.velocity + Vec3{(u(3) - 0.5f) * 2.0f * s.spread.x(), (u(4) - 0.5f) * 2.0f * s.spread.y(), (u(5) - 0.5f) * 2.0f * s.spread.z()};
        const double phase = static_cast<double>(u(6)) * math::kTau;
        const Vec3 origin{u(0) * s.box.x(), u(1) * s.box.y(), u(2) * s.box.z()};
        const Vec3 sway = s.sway > 0.0f ? Vec3{static_cast<float>(std::sin(time * s.sway_rate + phase)), static_cast<float>(std::cos(time * s.sway_rate * 0.7 + phase)) * 0.5f, static_cast<float>(std::sin(time * s.sway_rate * 1.3 + phase * 2.0))} * s.sway : Vec3{};

        Vec3 position;
        float fade = 1.0f;
        for (int axis = 0; axis < 3; ++axis) {
            const double extent = s.box[axis];
            if (extent <= 0.0) continue;
            double rel = std::fmod(static_cast<double>(origin[axis]) + static_cast<double>(velocity[axis]) * time + static_cast<double>(sway[axis]) - static_cast<double>(center[axis]) + extent * 0.5, extent);
            if (rel < 0.0) rel += extent;
            position.at(axis) = static_cast<float>(static_cast<double>(center[axis]) - extent * 0.5 + rel);
            const float edge = static_cast<float>(1.0 - std::fabs(rel / extent * 2.0 - 1.0));
            fade = std::min(fade, math::clamp(edge * 5.0f, 0.0f, 1.0f));
        }
        const float size = s.size * (1.0f + s.size_spread * (u(7) * 2.0f - 1.0f));
        particle(mesh, s, view, position, velocity, size, static_cast<float>(phase + time * s.spin), fade);
    }
}

void swirl(const EmitterSettings& s, const Wind& wind, const graphics::CameraState& camera, const View& view, double time, assets::MeshData& mesh) {
    wind.each_vortex(camera.eye, s.range, [&](const Vortex& v) {
        for (unsigned j = 0; j < s.per_vortex; ++j) {
            const std::uint64_t h = Random::hash64(v.id, j);
            const auto u = [h](std::uint64_t n) { return Random::to_unit(Random::hash64(h, n)); };
            const double raw = static_cast<double>(u(0)) + time * s.rise;
            const float lift = static_cast<float>(raw - std::floor(raw));
            const float angle = u(1) * math::kTau + static_cast<float>(time) * s.spin_rate * v.spin + lift * s.twist * v.spin;
            const float radius = v.radius * (0.15f + 0.85f * lift) * (0.8f + 0.4f * u(2));
            const Vec3 position = v.center + Vec3{math::cos(angle) * radius, lift * wind.settings.vortex_height, math::sin(angle) * radius};
            const Vec3 velocity = Vec3{-math::sin(angle) * v.spin, 0.25f, math::cos(angle) * v.spin} * (radius * s.spin_rate);
            const float size = s.size * (1.0f + s.size_spread * (u(3) * 2.0f - 1.0f));
            particle(mesh, s, view, position, velocity, size, angle, math::sin(lift * math::kPi));
        }
    });
}

}

void emit_particles(const EmitterSettings& s, const Wind* wind, const graphics::CameraState& camera, double time, graphics::Scene& scene) {
    assets::MeshData mesh = scene.borrow();
    mesh.vertices.reserve(static_cast<std::size_t>(s.count) * 4);
    mesh.indices.reserve(static_cast<std::size_t>(s.count) * 6);
    const View view = view_of(camera);
    if (s.per_vortex > 0 && wind) swirl(s, *wind, camera, view, time, mesh);
    else drift(s, camera, view, time, mesh);
    if (mesh.indices.empty()) return scene.give_back(std::move(mesh));

    scene.transients.push_back(std::move(mesh));
    graphics::DrawCommand command;
    command.transient = static_cast<std::uint32_t>(scene.transients.size());
    command.texture = s.texture;
    command.shader = s.shader;
    command.blend = true;
    scene.commands.push_back(command);
}

}
