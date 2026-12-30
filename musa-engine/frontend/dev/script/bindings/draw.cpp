#include "common.hpp"

namespace musa::script {

namespace {

void draw_hud(WrenVM* vm) {
    constexpr unsigned kDigits[10] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF};
    render::Scene& scene = vm_of(vm).host().scene;
    assets::MeshData mesh = scene.borrow();
    const float cx = 0.0075f, cy = 0.0133f;
    const auto number = [&](unsigned value, float right, float y, Vec4 color) {
        char text[12];
        const int length = std::snprintf(text, sizeof text, "%u", value);
        for (int d = 0; d < length; ++d) {
            const unsigned bits = kDigits[text[d] - '0'];
            const float left = right - static_cast<float>(length * 4 - 1) * cx;
            for (int row = 0; row < 5; ++row) {
                for (int col = 0; col < 3; ++col) {
                    if (!(bits >> (14 - (row * 3 + col)) & 1u)) continue;
                    const float x0 = left + (static_cast<float>(d) * 4.0f + static_cast<float>(col)) * cx;
                    const float y0 = y - static_cast<float>(row) * cy;
                    const auto first = static_cast<std::uint16_t>(mesh.vertices.size());
                    constexpr float kCorner[4][2] = {{0, 0}, {1, 0}, {1, -1}, {0, -1}};
                    for (const auto& c : kCorner) mesh.vertices.push_back(assets::make_vertex({x0 + c[0] * cx, y0 + c[1] * cy, 0}, {0, 1, 0}, 0, 0, color));
                    for (std::uint16_t k : {0, 1, 2, 0, 2, 3}) mesh.indices.push_back(static_cast<std::uint16_t>(first + k));
                }
            }
        }
    };
    number(scene.instances, 0.9f, 0.96f, Vec4{0.3f, 0.95f, 1.0f, 1});
    scene.transients.push_back(std::move(mesh));
    render::DrawCommand command;
    command.transient = static_cast<std::uint32_t>(scene.transients.size());
    command.blend = true;
    command.shader = assets::kShaderHud;
    scene.commands.push_back(command);
}

void draw_bar(WrenVM* vm) {
    double fraction = 0;
    if (!require_number(vm, 1, fraction)) return;
    fraction = std::clamp(fraction, 0.0, 1.0);
    assets::MeshData mesh = vm_of(vm).host().scene.borrow();
    const auto quad = [&](float x0, float x1, float y0, float y1, Vec4 color) {
        const auto first = static_cast<std::uint16_t>(mesh.vertices.size());
        const float xs[4] = {x0, x1, x1, x0}, ys[4] = {y1, y1, y0, y0};
        for (int i = 0; i < 4; ++i) mesh.vertices.push_back(assets::make_vertex({xs[i], ys[i], 0}, {0, 1, 0}, 0, 0, color));
        for (std::uint16_t k : {0, 1, 2, 0, 2, 3}) mesh.indices.push_back(static_cast<std::uint16_t>(first + k));
    };
    quad(-0.4f, 0.4f, -0.62f, -0.54f, Vec4{0.1f, 0.12f, 0.1f, 1.0f});
    quad(-0.39f, -0.39f + 0.78f * static_cast<float>(fraction), -0.61f, -0.55f, Vec4{0.45f, 0.85f, 0.35f, 1.0f});
    render::Scene& scene = vm_of(vm).host().scene;
    scene.transients.push_back(std::move(mesh));
    render::DrawCommand command;
    command.transient = static_cast<std::uint32_t>(scene.transients.size());
    command.blend = true;
    command.shader = assets::kShaderHud;
    scene.commands.push_back(command);
}

void draw_vignette(WrenVM* vm) {
    double strength = 0;
    if (!require_number(vm, 1, strength)) return;
    constexpr unsigned kSegments = 24;
    constexpr float kRadius[3] = {0.62f, 1.0f, 1.5f};
    const float alpha[3] = {0.0f, static_cast<float>(strength) * 0.3f, static_cast<float>(strength)};
    assets::MeshData mesh = vm_of(vm).host().scene.borrow();
    for (unsigned ring = 0; ring < 3; ++ring) {
        for (unsigned i = 0; i < kSegments; ++i) {
            const float a = static_cast<float>(i) / static_cast<float>(kSegments) * math::kTau;
            mesh.vertices.push_back(assets::make_vertex({math::cos(a) * kRadius[ring] * 1.25f, math::sin(a) * kRadius[ring], 0}, {0, 1, 0}, 0, 0, Vec4{0.02f, 0.05f, 0.03f, alpha[ring]}));
        }
    }
    for (unsigned ring = 0; ring < 2; ++ring) {
        for (unsigned i = 0; i < kSegments; ++i) {
            const unsigned j = (i + 1) % kSegments;
            const auto at = [&](unsigned r, unsigned k) { return static_cast<std::uint16_t>(r * kSegments + k); };
            for (std::uint16_t k : {at(ring, i), at(ring + 1, i), at(ring + 1, j), at(ring, i), at(ring + 1, j), at(ring, j)}) mesh.indices.push_back(k);
        }
    }
    render::Scene& scene = vm_of(vm).host().scene;
    scene.transients.push_back(std::move(mesh));
    render::DrawCommand command;
    command.transient = static_cast<std::uint32_t>(scene.transients.size());
    command.blend = true;
    command.shader = assets::kShaderHud;
    scene.commands.push_back(command);
}


void draw_time(WrenVM* vm) {
    double t = 0;
    if (!require_number(vm, 1, t)) return;
    Host& host = vm_of(vm).host();
    host.scene.time = static_cast<float>(t);
    host.scene.terrain = host.terrain.state();
}

void draw_wind(WrenVM* vm) {
    Vec3 w;
    if (require_vec(vm, 1, 3, w)) vm_of(vm).host().scene.wind = w;
}


void draw_model(WrenVM* vm) {
    double mesh = 0, texture = 0, shader = 0;
    Vec3 position, rotation, scale;
    Vec4 tint;
    if (!require_number(vm, 1, mesh) || !require_number(vm, 2, texture) || !require_vec(vm, 3, 3, position) || !require_vec(vm, 4, 3, rotation) ||
        !require_vec(vm, 5, 3, scale) || !require_color(vm, 6, tint) || !require_number(vm, 7, shader)) return;
    render::DrawCommand command;
    command.shader = static_cast<assets::ShaderId>(shader);
    command.mesh = static_cast<assets::MeshId>(mesh);
    command.texture = vm_of(vm).host().library.texture(static_cast<assets::TextureId>(texture)) ? static_cast<assets::TextureId>(texture) : 0;
    command.model = math::Mat4::translation(position) * math::Mat4::rotation_y(rotation.y()) * math::Mat4::rotation_x(rotation.x()) *
                    math::Mat4::rotation_z(rotation.z()) * math::Mat4::scaling(scale);
    command.tint = tint;
    vm_of(vm).host().scene.commands.push_back(command);
}

void draw_clear(WrenVM* vm) {
    Vec4 color;
    if (require_color(vm, 1, color)) vm_of(vm).host().scene.clear = color;
}

void draw_light(WrenVM* vm) {
    Vec3 direction, color, ambient;
    if (!require_vec(vm, 1, 3, direction) || !require_vec(vm, 2, 3, color) || !require_vec(vm, 3, 3, ambient)) return;
    vm_of(vm).host().scene.light = {math::normalized(direction), color, ambient, ambient};
}

void draw_shadow_model(WrenVM* vm) {
    double mesh_id = 0, strength = 0;
    Vec3 position, rotation, scale;
    if (!require_number(vm, 1, mesh_id) || !require_vec(vm, 2, 3, position) || !require_vec(vm, 3, 3, rotation) || !require_vec(vm, 4, 3, scale) || !require_number(vm, 5, strength)) return;
    Host& host = vm_of(vm).host();
    const assets::MeshData* mesh = host.library.mesh(static_cast<assets::MeshId>(mesh_id));
    if (!mesh) return;
    world::ShadowBatch batch{&host.terrain, host.scene.light, host.scene.camera.eye};
    batch.reuse(host.scene.borrow());
    const math::Mat4 model = math::Mat4::translation(position) * math::Mat4::rotation_y(rotation.y()) * math::Mat4::rotation_x(rotation.x()) * math::Mat4::rotation_z(rotation.z()) * math::Mat4::scaling(scale);
    const float height = std::max(position.y() - batch.project(position).y(), 0.0f);
    batch.silhouette(*mesh, model, static_cast<float>(strength) * batch.strength() * std::clamp(1.0f - height / 40.0f, 0.3f, 1.0f));
    batch.flush(host.scene);
}

void draw_bounce(WrenVM* vm) {
    Vec3 color;
    if (require_vec(vm, 1, 3, color)) vm_of(vm).host().scene.light.ground = color;
}

void draw_shadow(WrenVM* vm) {
    Vec3 position;
    double radius = 0, strength = 0;
    if (!require_vec(vm, 1, 3, position) || !require_number(vm, 2, radius) || !require_number(vm, 3, strength)) return;
    Host& host = vm_of(vm).host();
    world::ShadowBatch batch{&host.terrain, host.scene.light, host.scene.camera.eye};
    batch.reuse(host.scene.borrow());
    const Vec3 ground = batch.project(position);
    const float height = std::max(position.y() - ground.y(), 0.0f);
    const float fade = std::clamp(1.0f - height / 40.0f, 0.3f, 1.0f);
    batch.blob(ground, static_cast<float>(radius) * (1.0f + height * 0.03f), static_cast<float>(strength) * batch.strength() * fade);
    batch.flush(host.scene);
}

void draw_fog(WrenVM* vm) {
    Vec3 color;
    double start = 0, end = 0;
    if (!require_vec(vm, 1, 3, color) || !require_number(vm, 2, start) || !require_number(vm, 3, end)) return;
    vm_of(vm).host().scene.fog = {color, static_cast<float>(start), static_cast<float>(end)};
}

void draw_camera(WrenVM* vm) {
    Vec3 eye, target;
    double fov = 0;
    if (!require_vec(vm, 1, 3, eye) || !require_vec(vm, 2, 3, target) || !require_number(vm, 3, fov)) return;
    auto& camera = vm_of(vm).host().scene.camera;
    camera.eye = eye;
    camera.target = target;
    camera.fov_y = static_cast<float>(fov) * (math::kPi / 180.0f);
}


}

void register_draw(Table& table) {
        table.add(true, "Draw", "model_(_,_,_,_,_,_,_)", draw_model);
        table.add(true, "Draw", "hud_()", draw_hud);
        table.add(true, "Draw", "vignette_(_)", draw_vignette);
        table.add(true, "Draw", "bar_(_)", draw_bar);
        table.add(true, "Draw", "time_(_)", draw_time);
        table.add(true, "Draw", "wind_(_)", draw_wind);
        table.add(true, "Draw", "clear_(_)", draw_clear);
        table.add(true, "Draw", "light_(_,_,_)", draw_light);
        table.add(true, "Draw", "bounce_(_)", draw_bounce);
        table.add(true, "Draw", "shadowModel_(_,_,_,_,_)", draw_shadow_model);
        table.add(true, "Draw", "shadow_(_,_,_)", draw_shadow);
        table.add(true, "Draw", "fog_(_,_,_)", draw_fog);
        table.add(true, "Draw", "camera_(_,_,_)", draw_camera);
}

}
