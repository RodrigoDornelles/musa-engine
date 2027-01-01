#include "musa-engine/infrastructure/dreamcast/device.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <kos.h>

namespace musa::graphics::dreamcast {

namespace {

constexpr int kVertexBuffer = 1536 * 1024;
constexpr std::size_t kVertexBudget = kVertexBuffer / sizeof(pvr_vertex_t) - 2048;
constexpr float kOverlayDepth = 100.0f;
constexpr int kMaxTexture = 1024;

math::Vec4 transform(const math::Mat4& m, float x, float y, float z, float w) {
    return math::Vec4{(m.columns[0] * math::splat(x) + m.columns[1] * math::splat(y)) + (m.columns[2] * math::splat(z) + m.columns[3] * math::splat(w))};
}

std::uint32_t channel(float value) { return static_cast<std::uint32_t>(math::clamp(value, 0.0f, 1.0f) * 255.0f); }

std::uint32_t packed(math::Vec4 color) {
    return channel(color.w()) << 24 | channel(color.x()) << 16 | channel(color.y()) << 8 | channel(color.z());
}

bool screen_space(const DrawCommand& command) {
    return command.shader == assets::kShaderHud || command.shader == assets::kShaderText;
}

int list_of(const DrawCommand& command) {
    if (command.blend) return PVR_LIST_TR_POLY;
    if (command.shader == assets::kShaderCutout || command.shader == assets::kShaderBillboard) return PVR_LIST_PT_POLY;
    return PVR_LIST_OP_POLY;
}

int texture_side(int size) {
    int side = 8;
    while (side < size && side < kMaxTexture) side *= 2;
    return side;
}

std::vector<std::uint32_t> twiddle_axis(std::size_t length, std::size_t other, unsigned lane) {
    const std::size_t shorter = std::min(length, other);
    std::vector<std::uint32_t> offsets(length);
    for (std::size_t value = 0; value < length; ++value) {
        std::uint32_t offset = 0;
        unsigned bit = 0;
        for (; (std::size_t{1} << bit) < shorter; ++bit) offset |= ((value >> bit) & 1u) << (2 * bit + lane);
        offsets[value] = offset | static_cast<std::uint32_t>(value >> bit) << (2 * bit);
    }
    return offsets;
}

std::uint16_t texel(const assets::TextureData& data, std::size_t index) {
    const std::uint8_t* bytes = data.bytes.data() + index * assets::bytes_per_pixel(data.format);
    if (data.format == assets::PixelFormat::Alpha8) return static_cast<std::uint16_t>(0x0fff | (bytes[0] >> 4) << 12);
    if (data.format == assets::PixelFormat::Rgba8888) {
        return static_cast<std::uint16_t>((bytes[3] >> 4) << 12 | (bytes[0] >> 4) << 8 | (bytes[1] >> 4) << 4 | bytes[2] >> 4);
    }
    std::uint16_t value = 0;
    std::memcpy(&value, bytes, sizeof value);
    if (data.format == assets::PixelFormat::Rgba5551) return static_cast<std::uint16_t>(value >> 1 | value << 15);
    return value;
}

}

Device::Device() {
    pvr_init_params_t params{};
    params.opb_sizes[PVR_LIST_OP_POLY] = PVR_BINSIZE_32;
    params.opb_sizes[PVR_LIST_TR_POLY] = PVR_BINSIZE_32;
    params.opb_sizes[PVR_LIST_PT_POLY] = PVR_BINSIZE_16;
    params.vertex_buf_size = kVertexBuffer;
    params.autosort_disabled = 1;
    params.opb_overflow_count = 3;
    pvr_init(&params);

    assets::TextureData white = assets::make_texture(8, 8, assets::PixelFormat::Rgb565);
    std::fill(white.bytes.begin(), white.bytes.end(), std::uint8_t{0xff});
    upload(white_, white);
}

Device::~Device() {
    release_textures();
    if (white_.data) pvr_mem_free(white_.data);
    pvr_shutdown();
}

std::vector<std::string> Device::take_errors() {
    std::vector<std::string> out;
    out.swap(errors_);
    return out;
}

void Device::release_textures() {
    for (auto& [id, texture] : textures_) {
        if (texture.data) pvr_mem_free(texture.data);
    }
    textures_.clear();
}

bool Device::upload(Texture& texture, const assets::TextureData& data) {
    const bool fresh = !texture.data;
    const int width = texture_side(data.width);
    const int height = texture_side(data.height);
    if (data.width <= 0 || data.height <= 0 || data.bytes.size() < static_cast<std::size_t>(data.width) * data.height * assets::bytes_per_pixel(data.format)) return false;
    if (!texture.data) {
        texture.data = pvr_mem_malloc(static_cast<std::size_t>(width) * height * 2);
        if (!texture.data) {
            errors_.emplace_back("dreamcast: out of texture memory");
            return false;
        }
    }
    auto* target = static_cast<std::uint16_t*>(texture.data);
    const std::vector<std::uint32_t> across = twiddle_axis(width, height, 1);
    const std::vector<std::uint32_t> down = twiddle_axis(height, width, 0);
    std::vector<std::uint32_t> columns(width);
    for (int x = 0; x < width; ++x) columns[x] = x * data.width / width;
    const auto write = [&](int first, int last) {
        for (int y = first; y < last; ++y) {
            const std::size_t row = static_cast<std::size_t>(y * data.height / height) * data.width;
            for (int x = 0; x < width; ++x) target[across[x] | down[y]] = texel(data, row + columns[x]);
        }
    };
    if (fresh || texture.revision != data.revision || texture.updates > data.updates.size() || width != data.width || height != data.height) {
        write(0, height);
    } else {
        for (std::size_t i = texture.updates; i < data.updates.size(); ++i) {
            write(std::clamp(data.updates[i].top, 0, height), std::clamp(data.updates[i].top + data.updates[i].rows, 0, height));
        }
    }

    texture.width = width;
    texture.height = height;
    texture.format = data.format == assets::PixelFormat::Rgb565     ? PVR_TXRFMT_RGB565
                     : data.format == assets::PixelFormat::Rgba5551 ? PVR_TXRFMT_ARGB1555
                                                                    : PVR_TXRFMT_ARGB4444;
    texture.format |= PVR_TXRFMT_TWIDDLED;
    texture.updates = data.updates.size();
    if (data.revision) texture.shown = data.bytes;
    texture.revision = data.revision;
    texture.smooth = data.smooth;
    texture.clamp = data.clamp;
    return true;
}

const Device::Texture& Device::texture_for(assets::TextureId id, const assets::Library& library) {
    if (id == 0) return white_;
    const assets::TextureData* data = library.texture(id);
    const auto found = textures_.find(id);
    if (found != textures_.end()) {
        Texture& texture = found->second;
        if (data && data->revision && texture.revision != data->revision && texture.shown == data->bytes) texture.revision = data->revision;
        if (data && (texture.updates != data->updates.size() || texture.revision != data->revision)) upload(texture, *data);
        return texture.data ? texture : white_;
    }
    if (!data) return white_;
    Texture& texture = textures_[id];
    return upload(texture, *data) ? texture : white_;
}

void Device::build_points(const Scene& scene, const assets::MeshData& mesh, const DrawCommand& command, const math::Mat4& view_projection) {
    const math::Mat4& model = command.model;
    const bool overlay = screen_space(command);
    const bool shadow = command.shader == assets::kShaderShadow;
    const bool billboard = command.shader == assets::kShaderBillboard;
    const bool batch = command.shader == assets::kShaderBatchBillboard;
    const bool foliage = command.shader == assets::kShaderCutout;
    const bool unlit = command.shader != 0 && command.shader < assets::kShaderBuiltinFirst;
    const math::Vec4 tint = command.tint;
    const math::Vec3 toward = -scene.light.direction;
    const float fog_span = scene.fog.end - scene.fog.start;

    points_.clear();
    points_.reserve(mesh.vertices.size());
    for (const assets::Vertex& vertex : mesh.vertices) {
        Point point;
        point.u = vertex.uv[0] / assets::kUvScale;
        point.v = vertex.uv[1] / assets::kUvScale;
        const float* p = vertex.position;
        const math::Vec4 color{vertex.color[0] / 255.0f, vertex.color[1] / 255.0f, vertex.color[2] / 255.0f, vertex.color[3] / 255.0f};
        if (overlay) {
            point.clip = math::Vec4{p[0], p[1], 0.0f, 1.0f};
            point.color = color;
            points_.push_back(point);
            continue;
        }

        if (billboard) {
            const math::Vec3 centre{model.columns[3][0], model.columns[3][1], model.columns[3][2]};
            const float scale = math::length(math::Vec3{model.columns[0][0], model.columns[0][1], model.columns[0][2]});
            const math::Vec3 forward = math::normalized(math::Vec3{centre.x() - scene.camera.eye.x(), 0.0f, centre.z() - scene.camera.eye.z()});
            const math::Vec3 world = centre + math::Vec3{-forward.z(), 0.0f, forward.x()} * (p[0] * scale) + math::Vec3{0.0f, p[1] * scale, 0.0f};
            point.clip = transform(view_projection, world.x(), world.y(), world.z(), 1.0f);
            point.color = math::Vec4{color.x() * tint.x(), color.y() * tint.y(), color.z() * tint.z(), 1.0f};
        } else if (batch) {
            const float size = color.w() * 64.0f * (vertex.normal[2] / 127.0f) * 2.0f;
            const math::Vec3 forward = math::normalized(math::Vec3{p[0] - scene.camera.eye.x(), 0.0f, p[2] - scene.camera.eye.z()});
            const math::Vec3 world = math::Vec3{p[0], p[1], p[2]} + math::Vec3{-forward.z(), 0.0f, forward.x()} * (vertex.normal[0] / 127.0f * size * color.x() * 2.0f) +
                                     math::Vec3{0.0f, vertex.normal[1] / 127.0f * size, 0.0f};
            point.clip = transform(view_projection, world.x(), world.y(), world.z(), 1.0f);
            point.color = math::Vec4{tint.x(), tint.y(), tint.z(), 1.0f};
        } else if (shadow) {
            point.clip = transform(view_projection, p[0], p[1], p[2], 1.0f);
            point.color = color;
        } else {
            const math::Vec4 world = transform(model, p[0], p[1], p[2], 1.0f);
            point.clip = transform(view_projection, world.x(), world.y(), world.z(), 1.0f);
            if (unlit) {
                point.color = color * tint;
            } else {
                const math::Vec4 turned = transform(model, vertex.normal[0] / 127.0f, vertex.normal[1] / 127.0f, vertex.normal[2] / 127.0f, 0.0f);
                const math::Vec3 n = math::normalized(math::Vec3{turned.x(), command.mirrored ? -turned.y() : turned.y(), turned.z()});
                const float facing = math::dot(n, toward);
                math::Vec3 lit;
                if (foliage) {
                    lit = scene.light.ambient + scene.light.color * std::fabs(facing);
                } else {
                    const float diffuse = std::max(facing + 0.2f, 0.0f) * 0.8333f;
                    lit = math::lerp(scene.light.ground, scene.light.ambient, n.y() * 0.5f + 0.5f) + scene.light.color * diffuse;
                }
                point.color = math::Vec4{color.x() * tint.x() * lit.x(), color.y() * tint.y() * lit.y(), color.z() * tint.z() * lit.z(), color.w() * tint.w()};
            }
        }

        if (fog_span > 0.0f && point.clip.w() > scene.fog.start) {
            const float f = math::clamp((point.clip.w() - scene.fog.start) / fog_span, 0.0f, 1.0f);
            if (shadow) {
                point.color.at(3) = point.color.w() * (1.0f - f);
            } else {
                point.color = math::Vec4{point.color.x() * (1.0f - f), point.color.y() * (1.0f - f), point.color.z() * (1.0f - f), point.color.w()};
                point.offset = math::Vec4{scene.fog.color.x() * f, scene.fog.color.y() * f, scene.fog.color.z() * f, 0.0f};
            }
        }
        points_.push_back(point);
    }
}

void Device::triangle(const Point& a, const Point& b, const Point& c, const Target& target, float near_plane) {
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
            clipped[count++] = {math::lerp(from.clip, to.clip, t), math::lerp(from.color, to.color, t), math::lerp(from.offset, to.offset, t),
                                math::lerp(from.u, to.u, t), math::lerp(from.v, to.v, t)};
        }
    }
    if (count < 3) return;
    if (submitted_ + count > kVertexBudget) {
        full_ = true;
        return;
    }

    if (!header_sent_) {
        pvr_prim(header_, sizeof(pvr_poly_hdr_t));
        header_sent_ = true;
    }

    const float half_width = static_cast<float>(target.width) * 0.5f;
    const float half_height = static_cast<float>(target.height) * 0.5f;
    const int strip[4] = {0, 1, count == 4 ? 3 : 2, 2};
    for (int i = 0; i < count; ++i) {
        const Point& point = clipped[strip[i]];
        const float inverse = 1.0f / point.clip.w();
        pvr_vertex_t vertex{};
        vertex.flags = i == count - 1 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
        vertex.x = half_width + point.clip.x() * inverse * half_width;
        vertex.y = half_height - point.clip.y() * inverse * half_height;
        vertex.z = near_plane > 0.0f ? inverse : kOverlayDepth;
        vertex.u = point.u;
        vertex.v = point.v;
        vertex.argb = packed(point.color);
        vertex.oargb = packed(point.offset);
        pvr_prim(&vertex, sizeof vertex);
    }
    submitted_ += count;
    stats_.triangles += static_cast<std::uint64_t>(count - 2);
}

void Device::draw(const Scene& scene, const assets::Library& library, const DrawCommand& command, const math::Mat4& view_projection, int list, Target target) {
    const assets::MeshData* mesh = nullptr;
    if (!command.transient) mesh = library.mesh(command.mesh);
    else if (command.transient <= scene.transients.size()) mesh = &scene.transients[command.transient - 1];
    if (!mesh || mesh->indices.empty()) return;

    const bool overlay = screen_space(command);
    const Texture& texture = texture_for(command.texture, library);

    pvr_poly_cxt_t context;
    pvr_poly_cxt_txr(&context, static_cast<pvr_list_t>(list), texture.format, texture.width, texture.height, texture.data,
                     texture.smooth ? PVR_FILTER_BILINEAR : PVR_FILTER_NEAREST);
    context.gen.culling = PVR_CULLING_NONE;
    context.gen.specular = PVR_SPECULAR_ENABLE;
    context.txr.uv_clamp = texture.clamp ? PVR_UVCLAMP_UV : PVR_UVCLAMP_NONE;
    context.txr.env = PVR_TXRENV_MODULATEALPHA;
    if (list == PVR_LIST_TR_POLY) context.depth.write = PVR_DEPTHWRITE_DISABLE;
    if (overlay) context.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    pvr_poly_hdr_t header;
    pvr_poly_compile(&header, &context);
    header_ = &header;
    header_sent_ = false;

    build_points(scene, *mesh, command, view_projection);
    const float near_plane = overlay ? 0.0f : scene.camera.near_plane;
    for (std::size_t i = 0; i + 2 < mesh->indices.size(); i += 3) {
        triangle(points_[mesh->indices[i]], points_[mesh->indices[i + 1]], points_[mesh->indices[i + 2]], target, near_plane);
    }
    (command.transient ? stats_.streamed_vertices : stats_.static_vertices) += mesh->vertices.size();
    ++stats_.draws;
}

void Device::render(const Scene& scene, const assets::Library& library, Target target) {
    stats_ = {};
    submitted_ = 0;
    const bool was_full = full_;
    const float aspect = static_cast<float>(target.width) / static_cast<float>(target.height);
    const math::Mat4 view_projection = math::Mat4::perspective(scene.camera.fov_y, aspect, scene.camera.near_plane, scene.camera.far_plane) *
                                       math::Mat4::look_at(scene.camera.eye, scene.camera.target, scene.camera.up);

    pvr_set_bg_color(scene.clear.x(), scene.clear.y(), scene.clear.z());
    pvr_wait_ready();
    if (library.uid() != library_uid_) {
        release_textures();
        library_uid_ = library.uid();
    }
    pvr_scene_begin();
    for (const int list : {PVR_LIST_OP_POLY, PVR_LIST_PT_POLY, PVR_LIST_TR_POLY}) {
        pvr_list_begin(static_cast<pvr_list_t>(list));
        for (const DrawCommand& command : scene.commands) {
            if (list_of(command) == list) draw(scene, library, command, view_projection, list, target);
        }
        pvr_list_finish();
    }
    pvr_scene_finish();
    if (full_ && !was_full) errors_.emplace_back("dreamcast: vertex buffer full, triangles dropped");
}

}
