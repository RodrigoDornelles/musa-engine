#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>

#include "musa-engine/backend/assets/mesh.hpp"
#include "musa-engine/backend/assets/pixel.hpp"
#include "musa-engine/common/result/result.hpp"

namespace musa::assets {

struct Model {
    MeshData mesh;
    std::optional<TextureData> texture;
};

Result<TextureData> decode_image(std::span<const std::uint8_t> bytes, PixelFormat format);
struct ModelRequest {
    std::string node;
    float height = 0.0f;
    PixelFormat texture_format = PixelFormat::Rgb565;
};

Result<Model> load_model(const std::filesystem::path& file, const ModelRequest& request);

}
