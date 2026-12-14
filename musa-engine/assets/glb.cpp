#include "musa-engine/assets/glb.hpp"

#include <memory>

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
        tint = Vec4{f[0], f[1], f[2], f[3]};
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

}

Result<TextureData> decode_image(std::span<const std::uint8_t> bytes, PixelFormat format) {
    int width = 0, height = 0, channels = 0;
    const std::unique_ptr<stbi_uc, ImageDeleter> pixels{stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height, &channels, 4)};
    if (!pixels) return failure("image decode failed");
    return convert_rgba8(pixels.get(), width, height, format);
}

Result<Model> load_glb(std::span<const std::uint8_t> bytes, PixelFormat texture_format) {
    cgltf_options options{};
    cgltf_data* raw = nullptr;
    if (cgltf_parse(&options, bytes.data(), bytes.size(), &raw) != cgltf_result_success) return failure("not a valid glTF binary");
    const std::unique_ptr<cgltf_data, GltfDeleter> data{raw};
    if (cgltf_load_buffers(&options, raw, nullptr) != cgltf_result_success) return failure("glTF buffers are not embedded");

    Model model;
    for (cgltf_size n = 0; n < raw->nodes_count; ++n) {
        const cgltf_node& node = raw->nodes[n];
        if (!node.mesh) continue;
        float world[16];
        cgltf_node_transform_world(&node, world);
        for (cgltf_size p = 0; p < node.mesh->primitives_count; ++p) {
            if (auto added = append_primitive(model.mesh, node.mesh->primitives[p], world); !added) return std::unexpected{added.error()};
        }
    }
    if (model.mesh.indices.empty()) return failure("glTF has no triangles");

    if (const cgltf_image* image = first_base_color_image(*raw); image && image->buffer_view) {
        const auto* encoded = static_cast<const std::uint8_t*>(image->buffer_view->buffer->data) + image->buffer_view->offset;
        if (auto texture = decode_image({encoded, image->buffer_view->size}, texture_format)) model.texture = std::move(*texture);
    }
    return model;
}

}
