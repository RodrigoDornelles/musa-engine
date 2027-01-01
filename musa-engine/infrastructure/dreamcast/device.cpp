#include "musa-engine/infrastructure/dreamcast/device.hpp"

#include <kos.h>

namespace musa::graphics::dreamcast {

namespace {

math::Vec4 transform(const math::Mat4& m, float x, float y, float z, float w) {
    return math::Vec4{(m.columns[0] * math::splat(x) + m.columns[1] * math::splat(y)) + (m.columns[2] * math::splat(z) + m.columns[3] * math::splat(w))};
}

std::uint32_t channel(float value) { return static_cast<std::uint32_t>(math::clamp(value, 0.0f, 1.0f) * 255.0f); }

std::uint32_t packed(math::Vec4 color) {
    return 0xff000000u | channel(color.x()) << 16 | channel(color.y()) << 8 | channel(color.z());
}

math::Vec4 shade(const Scene& scene, const assets::Vertex& vertex, const DrawCommand& command) {
    math::Vec4 normal = transform(command.model, vertex.normal[0] / 127.0f, vertex.normal[1] / 127.0f, vertex.normal[2] / 127.0f, 0.0f);
    if (command.mirrored) normal.at(1) = -normal.y();
    const math::Vec3 n = math::normalized(math::Vec3{normal.x(), normal.y(), normal.z()});
    const float diffuse = std::max(math::dot(n, -scene.light.direction) + 0.2f, 0.0f) * 0.8333f;
    const math::Vec3 sky = math::lerp(scene.light.ground, scene.light.ambient, n.y() * 0.5f + 0.5f);
    const math::Vec3 lit = sky + scene.light.color * diffuse;
    return math::Vec4{vertex.color[0] / 255.0f * command.tint.x() * lit.x(), vertex.color[1] / 255.0f * command.tint.y() * lit.y(),
                      vertex.color[2] / 255.0f * command.tint.z() * lit.z(), 1.0f};
}

}

Device::Device() {
    pvr_init_defaults();
}

Device::~Device() {
    pvr_shutdown();
}

std::vector<std::string> Device::take_errors() {
    std::vector<std::string> out;
    out.swap(errors_);
    return out;
}

void Device::triangle(const Point& a, const Point& b, const Point& c, const Target& target, float near_plane, bool mirrored) {
    const Point* input[3] = {&a, &b, &c};
    Point clipped[4];
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        const Point& from = *input[i];
        const Point& to = *input[(i + 1) % 3];
        const float from_side = from.clip.w() - near_plane;
        const float to_side = to.clip.w() - near_plane;
        if (from_side >= 0.0f) clipped[count++] = from;
        if ((from_side >= 0.0f) != (to_side >= 0.0f)) {
            const float t = from_side / (from_side - to_side);
            clipped[count++] = {math::lerp(from.clip, to.clip, t), math::lerp(from.color, to.color, t)};
        }
    }
    if (count < 3) return;

    pvr_vertex_t out[4];
    const float half_width = static_cast<float>(target.width) * 0.5f;
    const float half_height = static_cast<float>(target.height) * 0.5f;
    for (int i = 0; i < count; ++i) {
        const float inverse = 1.0f / clipped[i].clip.w();
        out[i] = {};
        out[i].flags = PVR_CMD_VERTEX;
        out[i].x = half_width + clipped[i].clip.x() * inverse * half_width;
        out[i].y = half_height - clipped[i].clip.y() * inverse * half_height;
        out[i].z = inverse;
        out[i].argb = packed(clipped[i].color);
    }

    const float area = (out[1].x - out[0].x) * (out[2].y - out[0].y) - (out[2].x - out[0].x) * (out[1].y - out[0].y);
    if (mirrored ? area <= 0.0f : area >= 0.0f) return;

    const int strip[4] = {0, 1, count == 4 ? 3 : 2, 2};
    for (int i = 0; i < count; ++i) {
        pvr_vertex_t vertex = out[strip[i]];
        if (i == count - 1) vertex.flags = PVR_CMD_VERTEX_EOL;
        pvr_prim(&vertex, sizeof vertex);
    }
    stats_.triangles += static_cast<std::uint64_t>(count - 2);
}

void Device::render(const Scene& scene, const assets::Library& library, Target target) {
    stats_ = {};
    const float aspect = static_cast<float>(target.width) / static_cast<float>(target.height);
    const math::Mat4 view_projection = math::Mat4::perspective(scene.camera.fov_y, aspect, scene.camera.near_plane, scene.camera.far_plane) *
                                       math::Mat4::look_at(scene.camera.eye, scene.camera.target, scene.camera.up);

    pvr_poly_cxt_t context;
    pvr_poly_hdr_t header;
    pvr_poly_cxt_col(&context, PVR_LIST_OP_POLY);
    context.gen.culling = PVR_CULLING_NONE;
    pvr_poly_compile(&header, &context);

    pvr_set_bg_color(scene.clear.x(), scene.clear.y(), scene.clear.z());
    pvr_wait_ready();
    pvr_scene_begin();
    pvr_list_begin(PVR_LIST_OP_POLY);
    pvr_prim(&header, sizeof header);

    for (const DrawCommand& command : scene.commands) {
        if (command.blend || command.shader == assets::kShaderHud || command.shader == assets::kShaderText) continue;
        const assets::MeshData* mesh = nullptr;
        if (!command.transient) mesh = library.mesh(command.mesh);
        else if (command.transient <= scene.transients.size()) mesh = &scene.transients[command.transient - 1];
        if (!mesh) continue;

        const math::Mat4 full = view_projection * command.model;
        points_.clear();
        for (const assets::Vertex& vertex : mesh->vertices) {
            points_.push_back({transform(full, vertex.position[0], vertex.position[1], vertex.position[2], 1.0f), shade(scene, vertex, command)});
        }
        for (std::size_t i = 0; i + 2 < mesh->indices.size(); i += 3) {
            triangle(points_[mesh->indices[i]], points_[mesh->indices[i + 1]], points_[mesh->indices[i + 2]], target, scene.camera.near_plane, command.mirrored);
        }
        stats_.static_vertices += mesh->vertices.size();
        ++stats_.draws;
    }

    pvr_list_finish();
    pvr_scene_finish();
}

}
