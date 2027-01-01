#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "musa-engine/backend/assets/mesh.hpp"
#include "musa-engine/backend/assets/pixel.hpp"

namespace musa::assets {

using MeshId = std::uint32_t;
using TextureId = std::uint32_t;
using ShaderId = std::uint32_t;

inline constexpr ShaderId kShaderCutout = 0x00FFFF01u;
inline constexpr ShaderId kShaderBillboard = 0x00FFFF02u;
inline constexpr ShaderId kShaderBatchBillboard = 0x00FFFF03u;
inline constexpr ShaderId kShaderTerrain = 0x00FFFF04u;
inline constexpr ShaderId kShaderGround = 0x00FFFF05u;
inline constexpr ShaderId kShaderFlat = 0x00FFFF06u;
inline constexpr ShaderId kShaderHud = 0x00FFFF07u;
inline constexpr ShaderId kShaderShadow = 0x00FFFF08u;
inline constexpr ShaderId kShaderText = 0x00FFFF09u;
inline constexpr ShaderId kShaderGloss = 0x00FFFF0Au;
inline constexpr ShaderId kShaderBuiltinFirst = 0x00FFFF00u;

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
    MeshId reserve_mesh();
    TextureId reserve_texture();
    ShaderId reserve_shader();
    void fill(MeshId id, MeshData mesh);
    void fill(TextureId id, TextureData texture);
    void fill(ShaderId id, ShaderData shader);
    void release(MeshId id);
    void touch(MeshId id);
    std::uint32_t revision(MeshId id) const;

    const MeshData* mesh(MeshId id) const;
    MeshData* mesh(MeshId id);
    const TextureData* texture(TextureId id) const;
    TextureData* texture(TextureId id);
    const ShaderData* shader(ShaderId id) const;
    ShaderData* shader(ShaderId id);
    std::vector<MeshId> take_retired() const;
    std::uint64_t uid() const { return uid_; }

private:
    std::uint64_t uid_;
    std::vector<MeshData> meshes_;
    std::vector<bool> alive_;
    std::vector<std::uint32_t> mesh_revisions_;
    std::vector<TextureData> textures_;
    std::vector<bool> texture_ready_;
    std::vector<ShaderData> shaders_;
    std::vector<bool> shader_ready_;
    mutable std::vector<MeshId> retired_;
};

}
