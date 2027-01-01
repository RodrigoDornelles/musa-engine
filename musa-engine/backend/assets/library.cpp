#include "musa-engine/backend/assets/library.hpp"

#include <atomic>

namespace musa::assets {

namespace {

std::atomic<std::uint64_t> next_uid{1};

}

void ShaderData::set(const std::string& name, UniformValue value) {
    for (auto& [key, existing] : params) {
        if (key == name) {
            existing = value;
            return;
        }
    }
    params.emplace_back(name, value);
}

Library::Library() : uid_{next_uid.fetch_add(1)} {}

MeshId Library::add(MeshData mesh) {
    meshes_.push_back(std::move(mesh));
    alive_.push_back(true);
    mesh_revisions_.push_back(0);
    return static_cast<MeshId>(meshes_.size());
}

TextureId Library::add(TextureData texture) {
    textures_.push_back(std::move(texture));
    texture_ready_.push_back(true);
    return static_cast<TextureId>(textures_.size());
}

ShaderId Library::add(ShaderData shader) {
    shaders_.push_back(std::move(shader));
    shader_ready_.push_back(true);
    return static_cast<ShaderId>(shaders_.size());
}

MeshId Library::reserve_mesh() {
    meshes_.emplace_back();
    alive_.push_back(false);
    mesh_revisions_.push_back(0);
    return static_cast<MeshId>(meshes_.size());
}

TextureId Library::reserve_texture() {
    textures_.emplace_back();
    texture_ready_.push_back(false);
    return static_cast<TextureId>(textures_.size());
}

ShaderId Library::reserve_shader() {
    shaders_.emplace_back();
    shader_ready_.push_back(false);
    return static_cast<ShaderId>(shaders_.size());
}

void Library::fill(MeshId id, MeshData mesh) {
    if (id < 1 || id > meshes_.size()) return;
    meshes_[id - 1] = std::move(mesh);
    alive_[id - 1] = true;
    touch(id);
}

void Library::fill(TextureId id, TextureData texture) {
    if (id < 1 || id > textures_.size()) return;
    textures_[id - 1] = std::move(texture);
    texture_ready_[id - 1] = true;
}

void Library::fill(ShaderId id, ShaderData shader) {
    if (id < 1 || id > shaders_.size()) return;
    shaders_[id - 1] = std::move(shader);
    shader_ready_[id - 1] = true;
}

void Library::release(MeshId id) {
    if (id < 1 || id > meshes_.size() || !alive_[id - 1]) return;
    alive_[id - 1] = false;
    MeshData{}.vertices.swap(meshes_[id - 1].vertices);
    MeshData{}.indices.swap(meshes_[id - 1].indices);
    retired_.push_back(id);
    touch(id);
}

void Library::touch(MeshId id) {
    if (id >= 1 && id <= mesh_revisions_.size()) ++mesh_revisions_[id - 1];
}

std::uint32_t Library::revision(MeshId id) const { return id >= 1 && id <= mesh_revisions_.size() ? mesh_revisions_[id - 1] : 0; }

const MeshData* Library::mesh(MeshId id) const { return id >= 1 && id <= meshes_.size() && alive_[id - 1] ? &meshes_[id - 1] : nullptr; }

MeshData* Library::mesh(MeshId id) { return id >= 1 && id <= meshes_.size() && alive_[id - 1] ? &meshes_[id - 1] : nullptr; }

const TextureData* Library::texture(TextureId id) const { return id >= 1 && id <= textures_.size() && texture_ready_[id - 1] ? &textures_[id - 1] : nullptr; }

TextureData* Library::texture(TextureId id) { return id >= 1 && id <= textures_.size() && texture_ready_[id - 1] ? &textures_[id - 1] : nullptr; }

const ShaderData* Library::shader(ShaderId id) const { return id >= 1 && id <= shaders_.size() && shader_ready_[id - 1] ? &shaders_[id - 1] : nullptr; }

ShaderData* Library::shader(ShaderId id) { return id >= 1 && id <= shaders_.size() && shader_ready_[id - 1] ? &shaders_[id - 1] : nullptr; }

std::vector<MeshId> Library::take_retired() const {
    std::vector<MeshId> out;
    out.swap(retired_);
    return out;
}

}
