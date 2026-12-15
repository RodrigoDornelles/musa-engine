#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "musa-engine/assets/mesh.hpp"
#include "musa-engine/assets/pixel.hpp"

namespace musa::assets {

using MeshId = std::uint32_t;
using TextureId = std::uint32_t;
using ShaderId = std::uint32_t;

struct UniformValue {
    std::array<float, 4> values{};
    unsigned size = 1;
};

struct ShaderData {
    std::string vertex;
    std::string fragment;
    std::vector<std::pair<std::string, UniformValue>> params;

    void set(const std::string& name, UniformValue value);
};

class Library {
public:
    Library();

    MeshId add(MeshData mesh);
    TextureId add(TextureData texture);
    ShaderId add(ShaderData shader);
    void release(MeshId id);

    const MeshData* mesh(MeshId id) const;
    const TextureData* texture(TextureId id) const;
    const ShaderData* shader(ShaderId id) const;
    ShaderData* shader(ShaderId id);
    std::vector<MeshId> take_retired() const;
    std::uint64_t uid() const { return uid_; }

private:
    std::uint64_t uid_;
    std::vector<MeshData> meshes_;
    std::vector<bool> alive_;
    std::vector<TextureData> textures_;
    std::vector<ShaderData> shaders_;
    mutable std::vector<MeshId> retired_;
};

}
