#pragma once

#include <cstdint>
#include <vector>

#include "musa-engine/assets/mesh.hpp"
#include "musa-engine/assets/pixel.hpp"

namespace musa::assets {

using MeshId = std::uint32_t;
using TextureId = std::uint32_t;

class Library {
public:
    Library();

    MeshId add(MeshData mesh);
    TextureId add(TextureData texture);
    const MeshData* mesh(MeshId id) const;
    const TextureData* texture(TextureId id) const;
    std::uint64_t uid() const { return uid_; }

private:
    std::uint64_t uid_;
    std::vector<MeshData> meshes_;
    std::vector<TextureData> textures_;
};

}
