#include "musa-engine/backend/formats/models/glb.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "musa-engine/common/io/files.hpp"

#define CGLTF_IMPLEMENTATION
#include "cgltf.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#include "stb_image.h"

namespace musa::assets {

using math::Vec3;
using math::Vec4;

namespace {

struct ImageDeleter {
    void operator()(stbi_uc* pixels) const { stbi_image_free(pixels); }
};

struct GltfDeleter {
    void operator()(cgltf_data* data) const { cgltf_free(data); }
};

Vec3 transform_point(const float (&m)[16], Vec3 p) {
    return {m[0] * p.x() + m[4] * p.y() + m[8] * p.z() + m[12], m[1] * p.x() + m[5] * p.y() + m[9] * p.z() + m[13],
            m[2] * p.x() + m[6] * p.y() + m[10] * p.z() + m[14]};
}

Vec3 transform_direction(const float (&m)[16], Vec3 d) {
    return math::normalized(Vec3{m[0] * d.x() + m[4] * d.y() + m[8] * d.z(), m[1] * d.x() + m[5] * d.y() + m[9] * d.z(), m[2] * d.x() + m[6] * d.y() + m[10] * d.z()});
}

Result<void> append_primitive(MeshData& mesh, const cgltf_primitive& primitive, const float (&world)[16]) {
    if (primitive.type != cgltf_primitive_type_triangles) return {};
    const cgltf_accessor *positions = nullptr, *normals = nullptr, *uvs = nullptr, *colors = nullptr;
    for (cgltf_size i = 0; i < primitive.attributes_count; ++i) {
        const cgltf_attribute& attribute = primitive.attributes[i];
        if (attribute.type == cgltf_attribute_type_position) positions = attribute.data;
        else if (attribute.type == cgltf_attribute_type_normal) normals = attribute.data;
        else if (attribute.type == cgltf_attribute_type_texcoord && attribute.index == 0) uvs = attribute.data;
        else if (attribute.type == cgltf_attribute_type_color && attribute.index == 0) colors = attribute.data;
    }
    if (!positions || !primitive.indices) return failure("primitive without positions or indices");
    if (mesh.vertices.size() + positions->count > kMaxVertices) return failure("model exceeds 65535 vertices");

    Vec4 tint{1, 1, 1, 1};
    if (primitive.material && primitive.material->has_pbr_metallic_roughness) {
        const float* f = primitive.material->pbr_metallic_roughness.base_color_factor;
        tint = Vec4{__builtin_sqrtf(f[0]), __builtin_sqrtf(f[1]), __builtin_sqrtf(f[2]), f[3]};
    }

    const auto base = static_cast<std::uint16_t>(mesh.vertices.size());
    for (cgltf_size i = 0; i < positions->count; ++i) {
        float p[3] = {}, n[3] = {0, 1, 0}, uv[2] = {}, c[4] = {1, 1, 1, 1};
        cgltf_accessor_read_float(positions, i, p, 3);
        if (normals) cgltf_accessor_read_float(normals, i, n, 3);
        if (uvs) cgltf_accessor_read_float(uvs, i, uv, 2);
        if (colors) cgltf_accessor_read_float(colors, i, c, cgltf_num_components(colors->type) == 3 ? 3 : 4);
        const Vec4 color{c[0] * tint.x(), c[1] * tint.y(), c[2] * tint.z(), c[3] * tint.w()};
        mesh.vertices.push_back(make_vertex(transform_point(world, {p[0], p[1], p[2]}), transform_direction(world, {n[0], n[1], n[2]}), uv[0], uv[1], color));
    }
    for (cgltf_size i = 0; i < primitive.indices->count; ++i) {
        mesh.indices.push_back(static_cast<std::uint16_t>(base + cgltf_accessor_read_index(primitive.indices, i)));
    }
    if (!normals) {
        MeshData tail;
        tail.vertices.assign(mesh.vertices.begin() + base, mesh.vertices.end());
        for (cgltf_size i = 0; i < primitive.indices->count; ++i) tail.indices.push_back(static_cast<std::uint16_t>(cgltf_accessor_read_index(primitive.indices, i)));
        recompute_smooth_normals(tail);
        std::copy(tail.vertices.begin(), tail.vertices.end(), mesh.vertices.begin() + base);
    }
    return {};
}

const cgltf_image* first_base_color_image(const cgltf_data& data) {
    for (cgltf_size i = 0; i < data.materials_count; ++i) {
        const cgltf_material& material = data.materials[i];
        if (material.has_pbr_metallic_roughness && material.pbr_metallic_roughness.base_color_texture.texture) {
            return material.pbr_metallic_roughness.base_color_texture.texture->image;
        }
    }
    return nullptr;
}

bool inside_node_named(const cgltf_node* node, const std::string& name) {
    for (; node; node = node->parent) {
        if (node->name && name == node->name) return true;
    }
    return false;
}

void assign_sway(MeshData& mesh) {
    float low = 1e30f, high = -1e30f;
    for (const Vertex& vertex : mesh.vertices) {
        low = std::min(low, vertex.position[1]);
        high = std::max(high, vertex.position[1]);
    }
    const float span = std::max(high - low, 1e-4f);
    for (Vertex& vertex : mesh.vertices) {
        const float r = vertex.color[0] / 255.0f, g = vertex.color[1] / 255.0f, b = vertex.color[2] / 255.0f;
        const float t = (vertex.position[1] - low) / span;
        const bool leaf = g > r + 0.04f && g > b + 0.04f;
        set_sway(vertex, leaf ? 0.4f + 0.6f * t : 0.15f * t * t);
    }
}

void normalize(MeshData& mesh, float height) {
    Vec3 low{1e30f, 1e30f, 1e30f}, high{-1e30f, -1e30f, -1e30f};
    for (const Vertex& vertex : mesh.vertices) {
        low = math::minimum(low, position_of(vertex));
        high = math::maximum(high, position_of(vertex));
    }
    const float scale = height > 0.0f && high.y() > low.y() ? height / (high.y() - low.y()) : 1.0f;
    const float cx = (low.x() + high.x()) * 0.5f, cz = (low.z() + high.z()) * 0.5f;
    for (Vertex& vertex : mesh.vertices) {
        vertex.position[0] = (vertex.position[0] - cx) * scale;
        vertex.position[1] = (vertex.position[1] - low.y()) * scale;
        vertex.position[2] = (vertex.position[2] - cz) * scale;
    }
}

cgltf_result read_gltf_file(const cgltf_memory_options*, const cgltf_file_options*, const char* path, cgltf_size* size, void** data) {
    const auto bytes = read_file(path);
    if (!bytes) return cgltf_result_file_not_found;
    const std::size_t wanted = *size ? static_cast<std::size_t>(*size) : bytes->size();
    if (wanted > bytes->size()) return cgltf_result_io_error;
    void* copy = std::malloc(wanted ? wanted : 1);
    if (!copy) return cgltf_result_out_of_memory;
    std::memcpy(copy, bytes->data(), wanted);
    *size = wanted;
    *data = copy;
    return cgltf_result_success;
}

void release_gltf_file(const cgltf_memory_options*, const cgltf_file_options*, void* data) { std::free(data); }

}

Result<TextureData> decode_image(std::span<const std::uint8_t> bytes, PixelFormat format) {
    int width = 0, height = 0, channels = 0;
    const std::unique_ptr<stbi_uc, ImageDeleter> pixels{stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height, &channels, 4)};
    if (!pixels) return failure("image decode failed");
    return convert_rgba8(pixels.get(), width, height, format);
}

Result<Model> load_model(const std::filesystem::path& file, const ModelRequest& request) {
    cgltf_options options{};
    options.file.read = read_gltf_file;
    options.file.release = release_gltf_file;
    cgltf_data* raw = nullptr;
    if (cgltf_parse_file(&options, file.c_str(), &raw) != cgltf_result_success) return failure("not a valid glTF: " + file.string());
    const std::unique_ptr<cgltf_data, GltfDeleter> data{raw};
    if (cgltf_load_buffers(&options, raw, file.c_str()) != cgltf_result_success) return failure("glTF buffers are missing next to " + file.string());

    Model model;
    for (cgltf_size n = 0; n < raw->nodes_count; ++n) {
        const cgltf_node& node = raw->nodes[n];
        if (!node.mesh) continue;
        if (!request.node.empty() && !inside_node_named(&node, request.node)) continue;
        float world[16];
        cgltf_node_transform_world(&node, world);
        for (cgltf_size p = 0; p < node.mesh->primitives_count; ++p) {
            if (auto added = append_primitive(model.mesh, node.mesh->primitives[p], world); !added) return std::unexpected{added.error()};
        }
    }
    if (model.mesh.indices.empty()) return failure(request.node.empty() ? "glTF has no triangles" : "no triangles under node \"" + request.node + "\"");
    if (request.height > 0.0f) normalize(model.mesh, request.height);
    assign_sway(model.mesh);

    if (const cgltf_image* image = first_base_color_image(*raw)) {
        Result<TextureData> texture = failure("no image data");
        if (image->buffer_view) {
            const auto* encoded = static_cast<const std::uint8_t*>(image->buffer_view->buffer->data) + image->buffer_view->offset;
            texture = decode_image({encoded, image->buffer_view->size}, request.texture_format);
        } else if (image->uri && std::string_view{image->uri}.substr(0, 5) != "data:") {
            if (auto bytes = read_file(file.parent_path() / image->uri)) texture = decode_image(*bytes, request.texture_format);
        }
        if (texture) model.texture = std::move(*texture);
    }
    return model;
}

}
