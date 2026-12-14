#pragma once

#include <optional>
#include <span>

#include "musa-engine/assets/mesh.hpp"
#include "musa-engine/assets/pixel.hpp"
#include "musa-engine/core/result.hpp"

namespace musa::assets {

struct Model {
    MeshData mesh;
    std::optional<TextureData> texture;
};

Result<TextureData> decode_image(std::span<const std::uint8_t> bytes, PixelFormat format);
Result<Model> load_glb(std::span<const std::uint8_t> bytes, PixelFormat texture_format);

}
