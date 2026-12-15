#include "musa-engine/assets/library.hpp"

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
    return static_cast<MeshId>(meshes_.size());
}

TextureId Library::add(TextureData texture) {
    textures_.push_back(std::move(texture));
    return static_cast<TextureId>(textures_.size());
}

ShaderId Library::add(ShaderData shader) {
    shaders_.push_back(std::move(shader));
    return static_cast<ShaderId>(shaders_.size());
}

void Library::release(MeshId id) {
    if (id < 1 || id > meshes_.size() || !alive_[id - 1]) return;
    alive_[id - 1] = false;
    MeshData{}.vertices.swap(meshes_[id - 1].vertices);
    MeshData{}.indices.swap(meshes_[id - 1].indices);
    retired_.push_back(id);
}

const MeshData* Library::mesh(MeshId id) const { return id >= 1 && id <= meshes_.size() && alive_[id - 1] ? &meshes_[id - 1] : nullptr; }

MeshData* Library::mesh(MeshId id) { return id >= 1 && id <= meshes_.size() && alive_[id - 1] ? &meshes_[id - 1] : nullptr; }

const TextureData* Library::texture(TextureId id) const { return id >= 1 && id <= textures_.size() ? &textures_[id - 1] : nullptr; }

TextureData* Library::texture(TextureId id) { return id >= 1 && id <= textures_.size() ? &textures_[id - 1] : nullptr; }

const ShaderData* Library::shader(ShaderId id) const { return id >= 1 && id <= shaders_.size() ? &shaders_[id - 1] : nullptr; }

ShaderData* Library::shader(ShaderId id) { return id >= 1 && id <= shaders_.size() ? &shaders_[id - 1] : nullptr; }

std::vector<MeshId> Library::take_retired() const {
    std::vector<MeshId> out;
    out.swap(retired_);
    return out;
}

}
