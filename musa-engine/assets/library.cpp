#include "musa-engine/assets/library.hpp"

#include <atomic>

namespace musa::assets {

namespace {

std::atomic<std::uint64_t> next_uid{1};

}

Library::Library() : uid_{next_uid.fetch_add(1)} {}

MeshId Library::add(MeshData mesh) {
    meshes_.push_back(std::move(mesh));
    return static_cast<MeshId>(meshes_.size());
}

TextureId Library::add(TextureData texture) {
    textures_.push_back(std::move(texture));
    return static_cast<TextureId>(textures_.size());
}

const MeshData* Library::mesh(MeshId id) const { return id >= 1 && id <= meshes_.size() ? &meshes_[id - 1] : nullptr; }

const TextureData* Library::texture(TextureId id) const { return id >= 1 && id <= textures_.size() ? &textures_[id - 1] : nullptr; }

}
