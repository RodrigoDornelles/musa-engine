#include "musa-engine/backend/assets/pixel.hpp"

#include <algorithm>
#include <cstring>

namespace musa::assets {

void TextureData::put(int x, int y, unsigned r, unsigned g, unsigned b, unsigned a) {
    const std::size_t offset = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * bytes_per_pixel(format);
    switch (format) {
        case PixelFormat::Rgb565: {
            const std::uint16_t value = pack_rgb565(r, g, b);
            std::memcpy(&bytes[offset], &value, 2);
            break;
        }
        case PixelFormat::Rgba5551: {
            const std::uint16_t value = pack_rgba5551(r, g, b, a);
            std::memcpy(&bytes[offset], &value, 2);
            break;
        }
        case PixelFormat::Rgba8888:
            bytes[offset] = static_cast<std::uint8_t>(r);
            bytes[offset + 1] = static_cast<std::uint8_t>(g);
            bytes[offset + 2] = static_cast<std::uint8_t>(b);
            bytes[offset + 3] = static_cast<std::uint8_t>(a);
            break;
        case PixelFormat::Alpha8:
            bytes[offset] = static_cast<std::uint8_t>(a);
            break;
    }
}

void TextureData::blend(int x, int y, int w, int h, unsigned r, unsigned g, unsigned b, unsigned a) {
    if (format != PixelFormat::Rgb565 || a == 0 || w <= 0 || h <= 0) return;
    const int left = std::max(x, 0), top = std::max(y, 0);
    const int right = static_cast<int>(std::min<long long>(static_cast<long long>(x) + w, width));
    const int bottom = static_cast<int>(std::min<long long>(static_cast<long long>(y) + h, height));
    for (int row = top; row < bottom; ++row) {
        for (int column = left; column < right; ++column) {
            if (a >= 255) {
                put(column, row, r, g, b);
                continue;
            }
            std::uint16_t old = 0;
            std::memcpy(&old, &bytes[(static_cast<std::size_t>(row) * static_cast<std::size_t>(width) + static_cast<std::size_t>(column)) * 2], 2);
            const auto mix = [&](unsigned over, unsigned under) { return (over * a + under * (255 - a) + 127) / 255; };
            const unsigned red = old >> 11, green = (old >> 5) & 63u, blue = old & 31u;
            put(column, row, mix(r, (red << 3) | (red >> 2)), mix(g, (green << 2) | (green >> 4)), mix(b, (blue << 3) | (blue >> 2)));
        }
    }
}

TextureData make_texture(int width, int height, PixelFormat format) {
    TextureData texture;
    texture.width = width;
    texture.height = height;
    texture.format = format;
    texture.bytes.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * bytes_per_pixel(format), 0);
    return texture;
}

TextureData convert_rgba8(const std::uint8_t* rgba, int width, int height, PixelFormat format) {
    TextureData texture = make_texture(width, height, format);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const std::uint8_t* p = rgba + (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 4;
            texture.put(x, y, p[0], p[1], p[2], p[3]);
        }
    }
    return texture;
}

}
