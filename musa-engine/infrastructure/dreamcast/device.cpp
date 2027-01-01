#include "musa-engine/infrastructure/dreamcast/device.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <kos.h>
#include <dc/matrix.h>
#include <dc/sq.h>

namespace musa::graphics::dreamcast {

namespace {

constexpr int kVertexBuffer = 1536 * 1024;
constexpr std::size_t kVertexBudget = kVertexBuffer / sizeof(pvr_vertex_t) - 2048;
constexpr float kOverlayDepth = 100.0f;
constexpr int kMaxTexture = 1024;

void load(const math::Mat4& matrix) {
    alignas(32) static matrix_t internal;
    std::memcpy(&internal, &matrix.columns, sizeof internal);
    mat_load(&internal);
}

std::uint32_t mixed(std::uint32_t from, std::uint32_t to, float t) {
    std::uint32_t out = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
        const float a = static_cast<float>((from >> shift) & 0xffu);
        const float b = static_cast<float>((to >> shift) & 0xffu);
        out |= static_cast<std::uint32_t>(math::lerp(a, b, t)) << shift;
    }
    return out;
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

void store_rows(std::uint32_t* queue, const std::uint32_t* source, std::size_t stride, int width, const std::uint32_t* across, std::uint32_t row_offset) {
    const std::uint32_t* first = source;
    const std::uint32_t* second = first + stride;
    const std::uint32_t* third = second + stride;
    const std::uint32_t* fourth = third + stride;
    for (int x = 0; x < width; x += 4, first += 2, second += 2, third += 2, fourth += 2) {
        if ((x & 15) == 0) {
            dcache_pref_block(first + 8);
            dcache_pref_block(second + 8);
            dcache_pref_block(third + 8);
            dcache_pref_block(fourth + 8);
        }
        std::uint32_t* block = queue + ((across[x] | row_offset) >> 1);
        for (int half = 0; half < 2; ++half) {
            const std::uint32_t a = first[half], b = second[half], c = third[half], d = fourth[half];
            std::uint32_t* out = block + half * 4;
            out[0] = (a & 0xffffu) | (b << 16);
            out[1] = (a >> 16) | (b & 0xffff0000u);
            out[2] = (c & 0xffffu) | (d << 16);
            out[3] = (c >> 16) | (d & 0xffff0000u);
        }
        sq_flush(block);
    }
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
    const bool direct = data.format == assets::PixelFormat::Rgb565 && width == data.width && height == data.height;
    if (direct && (fresh || texture.revision != data.revision)) {
        const bool known = !fresh && texture.shown.size() == data.bytes.size();
        const std::size_t quad = static_cast<std::size_t>(width) * 8;
        const std::size_t stride = static_cast<std::size_t>(width) / 2;
        const auto* source = reinterpret_cast<const std::uint32_t*>(data.bytes.data());
        const std::uintptr_t direct_path = (reinterpret_cast<std::uintptr_t>(texture.data) & 0xffffffu) | PVR_TA_TEX_MEM;
        if (data.revision && !known) texture.shown.assign(data.bytes.size(), 0);
        std::uint32_t* queue = nullptr;
        for (int y = 0; y < height; y += 4) {
            const std::uint32_t* rows = source + static_cast<std::size_t>(y) * stride;
            std::uint8_t* kept = data.revision ? texture.shown.data() + static_cast<std::size_t>(y) * width * 2 : nullptr;
            if (known && kept && std::memcmp(kept, rows, quad) == 0) continue;
            if (!queue) queue = sq_lock(reinterpret_cast<void*>(direct_path));
            store_rows(queue, rows, stride, width, across.data(), down[y]);
            if (kept) std::memcpy(kept, rows, quad);
        }
        if (queue) sq_unlock();
    } else if (fresh || texture.revision != data.revision || texture.updates > data.updates.size() || width != data.width || height != data.height) {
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
    if (data.revision && !direct) texture.shown = data.bytes;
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
        if (data && (texture.updates != data->updates.size() || texture.revision != data->revision)) upload(texture, *data);
        return texture.data ? texture : white_;
    }
    if (!data) return white_;
    Texture& texture = textures_[id];
    return upload(texture, *data) ? texture : white_;
}

void Device::project(Point& point, float near_plane) const {
    const float inverse = 1.0f / point.w;
    point.x = half_width_ + point.clip_x * inverse * half_width_;
    point.y = half_height_ - point.clip_y * inverse * half_height_;
    point.depth = near_plane > 0.0f ? inverse : kOverlayDepth;
}

const std::uint32_t* Device::shaded(const Scene& scene, const assets::MeshData& mesh, const DrawCommand& command, std::uint32_t revision) {
    if (lit_draws_ == shaded_.size()) shaded_.emplace_back();
    Shaded& entry = shaded_[lit_draws_++];
    const Material material = material_of(scene, command);
    const assets::MeshId id = command.transient ? 0 : command.mesh;
    if (!id || entry.mesh != id || entry.revision != revision || entry.colors.size() != mesh.vertices.size() || std::memcmp(&entry.material, &material, sizeof material) != 0) {
        shade(mesh, material, entry.colors);
        entry.mesh = id;
        entry.revision = revision;
        entry.material = material;
    }
    return entry.colors.data();
}

const assets::Strips& Device::strips_for(const assets::MeshData& mesh, const DrawCommand& command, std::uint32_t revision) {
    if (command.transient) {
        assets::stripify(mesh.indices, transient_strips_);
        return transient_strips_;
    }
    const auto [found, fresh] = strips_.try_emplace(command.mesh);
    Stripped& entry = found->second;
    if (fresh || entry.revision != revision) {
        assets::stripify(assets::welded_indices(mesh), entry.strips);
        entry.strips.indices.shrink_to_fit();
        entry.strips.lengths.shrink_to_fit();
        entry.revision = revision;
    }
    return entry.strips;
}

void Device::build_points(const Scene& scene, const assets::MeshData& mesh, const DrawCommand& command, const math::Mat4& view_projection, std::uint32_t revision) {
    const math::Mat4& model = command.model;
    const bool overlay = screen_space(command);
    const bool shadow = command.shader == assets::kShaderShadow;
    const bool billboard = command.shader == assets::kShaderBillboard;
    const bool batch = command.shader == assets::kShaderBatchBillboard;
    const bool placed = !overlay && !billboard && !batch && !shadow;
    const math::Vec4 tint = command.tint;
    const float fog_span = scene.fog.end - scene.fog.start;
    const float near_plane = overlay ? 0.0f : scene.camera.near_plane;

    const bool foggy = !overlay && fog_span > 0.0f;
    const float fog_scale = foggy ? 1.0f / fog_span : 0.0f;
    constexpr float kByte = 1.0f / 255.0f;
    constexpr float kUv = 1.0f / assets::kUvScale;

    const std::uint32_t* colors = placed && !shadow ? shaded(scene, mesh, command, revision) : nullptr;
    points_.resize(mesh.vertices.size());
    if (!overlay) load(placed ? view_projection * model : view_projection);
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        const assets::Vertex& vertex = mesh.vertices[i];
        Point& point = points_[i];
        const float* p = vertex.position;
        float r = vertex.color[0] * kByte, g = vertex.color[1] * kByte, b = vertex.color[2] * kByte, a = vertex.color[3] * kByte;
        float cx, cy, cz = 0.0f, w = 1.0f;
        if (overlay) {
            cx = p[0], cy = p[1];
        } else if (billboard) {
            const math::Vec3 centre{model.columns[3][0], model.columns[3][1], model.columns[3][2]};
            const float scale = math::length(math::Vec3{model.columns[0][0], model.columns[0][1], model.columns[0][2]});
            const math::Vec3 forward = math::normalized(math::Vec3{centre.x() - scene.camera.eye.x(), 0.0f, centre.z() - scene.camera.eye.z()});
            const math::Vec3 world = centre + math::Vec3{-forward.z(), 0.0f, forward.x()} * (p[0] * scale) + math::Vec3{0.0f, p[1] * scale, 0.0f};
            cx = world.x(), cy = world.y(), cz = world.z(), w = 1.0f;
            mat_trans_nodiv(cx, cy, cz, w);
            r *= tint.x(), g *= tint.y(), b *= tint.z(), a = 1.0f;
        } else if (batch) {
            const float size = a * 64.0f * (vertex.normal[2] / 127.0f) * 2.0f;
            const math::Vec3 forward = math::normalized(math::Vec3{p[0] - scene.camera.eye.x(), 0.0f, p[2] - scene.camera.eye.z()});
            const math::Vec3 world = math::Vec3{p[0], p[1], p[2]} + math::Vec3{-forward.z(), 0.0f, forward.x()} * (vertex.normal[0] / 127.0f * size * r * 2.0f) +
                                     math::Vec3{0.0f, vertex.normal[1] / 127.0f * size, 0.0f};
            cx = world.x(), cy = world.y(), cz = world.z(), w = 1.0f;
            mat_trans_nodiv(cx, cy, cz, w);
            r = tint.x(), g = tint.y(), b = tint.z(), a = 1.0f;
        } else {
            cx = p[0], cy = p[1], cz = p[2], w = 1.0f;
            mat_trans_nodiv(cx, cy, cz, w);
        }

        point.oargb = 0;
        float keep = 1.0f;
        if (foggy && w > scene.fog.start) {
            const float f = math::clamp((w - scene.fog.start) * fog_scale, 0.0f, 1.0f);
            if (shadow) {
                a *= 1.0f - f;
            } else {
                keep = 1.0f - f;
                point.oargb = packed(scene.fog.color.x() * f, scene.fog.color.y() * f, scene.fog.color.z() * f, 0.0f);
            }
        }
        if (!colors) point.argb = packed(r * keep, g * keep, b * keep, a);
        else point.argb = keep < 1.0f ? fogged(colors[i], keep) : colors[i];
        point.clip_x = cx;
        point.clip_y = cy;
        point.w = w;
        point.u = vertex.uv[0] * kUv;
        point.v = vertex.uv[1] * kUv;
        if (w >= near_plane) project(point, near_plane);
    }
}

void Device::emit(const Point& point, std::uint32_t flags) {
    pvr_vertex_t* vertex = pvr_dr_target(direct_);
    vertex->flags = flags;
    vertex->x = point.x;
    vertex->y = point.y;
    vertex->z = point.depth;
    vertex->u = point.u;
    vertex->v = point.v;
    vertex->argb = point.argb;
    vertex->oargb = point.oargb;
    pvr_dr_commit(vertex);
}

void Device::send_header() {
    if (header_sent_) return;
    auto* target = reinterpret_cast<std::uint32_t*>(pvr_dr_target(direct_));
    const auto* source = static_cast<const std::uint32_t*>(header_);
    for (int i = 0; i < 8; ++i) target[i] = source[i];
    pvr_dr_commit(target);
    header_sent_ = true;
}

bool Device::whole(const Point& a, const Point& b, const Point& c, float near_plane) const { return a.w >= near_plane && b.w >= near_plane && c.w >= near_plane; }

bool Device::outside(const Point& a, const Point& b, const Point& c) const {
    const float width = half_width_ * 2.0f, height = half_height_ * 2.0f;
    return (a.x < 0.0f && b.x < 0.0f && c.x < 0.0f) || (a.x > width && b.x > width && c.x > width) || (a.y < 0.0f && b.y < 0.0f && c.y < 0.0f) ||
           (a.y > height && b.y > height && c.y > height);
}

void Device::run(const std::uint16_t* order, std::size_t count, const std::uint16_t* corners, float near_plane) {
    const std::size_t vertices = count + 2;
    if (count < 2 || submitted_ + vertices > kVertexBudget) {
        for (std::size_t i = 0; i < count; ++i) triangle(points_[corners[i * 3]], points_[corners[i * 3 + 1]], points_[corners[i * 3 + 2]], near_plane);
        return;
    }
    send_header();
    for (std::size_t i = 0; i < vertices; ++i) emit(points_[order[i]], i + 1 == vertices ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX);
    submitted_ += vertices;
    stats_.triangles += count;
}

void Device::strip(const std::uint16_t* order, std::size_t count, const std::uint16_t* corners, float near_plane) {
    std::size_t first = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const Point& a = points_[order[i]];
        const Point& b = points_[order[i + 1]];
        const Point& c = points_[order[i + 2]];
        if (whole(a, b, c, near_plane) && !outside(a, b, c)) continue;
        if (i > first) run(order + first, i - first, corners + first * 3, near_plane);
        run(order + i, 1, corners + i * 3, near_plane);
        first = i + 1;
    }
    if (count > first) run(order + first, count - first, corners + first * 3, near_plane);
}

void Device::triangle(const Point& a, const Point& b, const Point& c, float near_plane) {
    if (whole(a, b, c, near_plane)) {
        if (outside(a, b, c)) return;
        if (submitted_ + 3 > kVertexBudget) {
            full_ = true;
            return;
        }
        send_header();
        emit(a, PVR_CMD_VERTEX);
        emit(b, PVR_CMD_VERTEX);
        emit(c, PVR_CMD_VERTEX_EOL);
        submitted_ += 3;
        ++stats_.triangles;
        return;
    }

    const Point* input[3] = {&a, &b, &c};
    Point clipped[4];
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        const Point& from = *input[i];
        const Point& to = *input[(i + 1) % 3];
        const float from_side = from.w - near_plane;
        const float to_side = to.w - near_plane;
        if (from_side >= 0.0f) clipped[count++] = from;
        if ((from_side >= 0.0f) != (to_side >= 0.0f)) {
            const float t = from_side / (from_side - to_side);
            Point& cut = clipped[count++];
            cut.clip_x = math::lerp(from.clip_x, to.clip_x, t);
            cut.clip_y = math::lerp(from.clip_y, to.clip_y, t);
            cut.w = near_plane;
            cut.u = math::lerp(from.u, to.u, t);
            cut.v = math::lerp(from.v, to.v, t);
            cut.argb = mixed(from.argb, to.argb, t);
            cut.oargb = mixed(from.oargb, to.oargb, t);
            project(cut, near_plane);
        }
    }
    if (count < 3) return;
    if (submitted_ + count > kVertexBudget) {
        full_ = true;
        return;
    }

    send_header();
    const int strip[4] = {0, 1, count == 4 ? 3 : 2, 2};
    for (int i = 0; i < count; ++i) emit(clipped[strip[i]], i == count - 1 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX);
    submitted_ += count;
    stats_.triangles += static_cast<std::uint64_t>(count - 2);
}

void Device::draw(const Scene& scene, const assets::Library& library, const DrawCommand& command, const math::Mat4& view_projection, int list) {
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

    const std::uint32_t revision = command.transient ? 0 : library.revision(command.mesh);
    build_points(scene, *mesh, command, view_projection, revision);
    const float near_plane = overlay ? 0.0f : scene.camera.near_plane;
    const assets::Strips& strips = strips_for(*mesh, command, revision);
    const std::uint16_t* order = strips.indices.data();
    const std::uint16_t* corners = mesh->indices.data();
    for (const std::uint16_t length : strips.lengths) {
        strip(order, length, corners, near_plane);
        order += length + 2;
        corners += length * 3;
    }
    (command.transient ? stats_.streamed_vertices : stats_.static_vertices) += mesh->vertices.size();
    ++stats_.draws;
}

void Device::render(const Scene& scene, const assets::Library& library, Target target) {
    stats_ = {};
    submitted_ = 0;
    lit_draws_ = 0;
    half_width_ = static_cast<float>(target.width) * 0.5f;
    half_height_ = static_cast<float>(target.height) * 0.5f;
    const bool was_full = full_;
    const float aspect = static_cast<float>(target.width) / static_cast<float>(target.height);
    const math::Mat4 view_projection = math::Mat4::perspective(scene.camera.fov_y, aspect, scene.camera.near_plane, scene.camera.far_plane) *
                                       math::Mat4::look_at(scene.camera.eye, scene.camera.target, scene.camera.up);

    pvr_set_bg_color(scene.clear.x(), scene.clear.y(), scene.clear.z());
    pvr_wait_ready();
    if (library.uid() != library_uid_) {
        release_textures();
        shaded_.clear();
        strips_.clear();
        library_uid_ = library.uid();
    }
    for (const assets::MeshId id : library.take_retired()) strips_.erase(id);
    pvr_scene_begin();
    for (const int list : {PVR_LIST_OP_POLY, PVR_LIST_PT_POLY, PVR_LIST_TR_POLY}) {
        pvr_list_begin(static_cast<pvr_list_t>(list));
        pvr_dr_init(&direct_);
        for (const DrawCommand& command : scene.commands) {
            if (list_of(command) == list) draw(scene, library, command, view_projection, list);
        }
        pvr_dr_finish();
        pvr_list_finish();
    }
    pvr_scene_finish();
    if (full_ && !was_full) errors_.emplace_back("dreamcast: vertex buffer full, triangles dropped");
}

}
