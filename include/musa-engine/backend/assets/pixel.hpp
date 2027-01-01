#pragma once

#include <cstdint>
#include <vector>

namespace musa::assets {

enum class PixelFormat : std::uint8_t { Rgb565, Rgba5551, Rgba8888, Alpha8 };

constexpr unsigned bytes_per_pixel(PixelFormat format) { return format == PixelFormat::Rgba8888 ? 4 : (format == PixelFormat::Alpha8 ? 1 : 2); }

constexpr std::uint16_t pack_rgb565(unsigned r, unsigned g, unsigned b) {
    return static_cast<std::uint16_t>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

constexpr std::uint16_t pack_rgba5551(unsigned r, unsigned g, unsigned b, unsigned a) {
    return static_cast<std::uint16_t>(((r >> 3) << 11) | ((g >> 3) << 6) | ((b >> 3) << 1) | (a >= 128 ? 1u : 0u));
}

struct RowRange {
    int top = 0;
    int rows = 0;
};

struct TextureData {
    int width = 0;
    int height = 0;
    PixelFormat format = PixelFormat::Rgb565;
    bool smooth = false;
    bool mipmap = false;
    bool clamp = false;
    std::uint32_t revision = 0;
    std::vector<std::uint8_t> bytes;
    std::vector<RowRange> updates;

    void put(int x, int y, unsigned r, unsigned g, unsigned b, unsigned a = 255);
    void blend(int x, int y, int w, int h, unsigned r, unsigned g, unsigned b, unsigned a);
};

TextureData make_texture(int width, int height, PixelFormat format);
TextureData convert_rgba8(const std::uint8_t* rgba, int width, int height, PixelFormat format);

}
