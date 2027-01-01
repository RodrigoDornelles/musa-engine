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
    if (left >= right || top >= bottom) return;
    const int span = right - left;
    auto* line = reinterpret_cast<std::uint16_t*>(bytes.data()) + static_cast<std::size_t>(top) * static_cast<std::size_t>(width) + left;
    if (a >= 255) {
        const std::uint16_t value = pack_rgb565(r, g, b);
        for (int row = top; row < bottom; ++row, line += width) std::fill_n(line, span, value);
        return;
    }
    const auto mix = [&](unsigned over, unsigned under) { return (over * a + under * (255 - a) + 127) / 255; };
    const auto red = [&](unsigned old) { return mix(r, (old << 3) | (old >> 2)); };
    const auto green = [&](unsigned old) { return mix(g, (old << 2) | (old >> 4)); };
    const auto blue = [&](unsigned old) { return mix(b, (old << 3) | (old >> 2)); };
    if (static_cast<long long>(span) * (bottom - top) < 256) {
        constexpr std::uint32_t lanes = 0x07E0F81Fu;
        const std::uint32_t weight = (a * 32 + 127) / 255;
        const std::uint32_t colour = pack_rgb565(r, g, b);
        const std::uint32_t over = ((colour | colour << 16) & lanes) * weight + 0x02008010u;
        for (int row = top; row < bottom; ++row, line += width) {
            for (int column = 0; column < span; ++column) {
                const std::uint32_t old = line[column];
                const std::uint32_t mixed = ((((old | old << 16) & lanes) * (32 - weight) + over) >> 5) & lanes;
                line[column] = static_cast<std::uint16_t>(mixed | mixed >> 16);
            }
        }
        return;
    }
    std::uint16_t reds[32], greens[64], blues[32];
    for (unsigned old = 0; old < 32; ++old) {
        reds[old] = pack_rgb565(red(old), 0, 0);
        blues[old] = pack_rgb565(0, 0, blue(old));
    }
    for (unsigned old = 0; old < 64; ++old) greens[old] = pack_rgb565(0, green(old), 0);
    for (int row = top; row < bottom; ++row, line += width) {
        for (int column = 0; column < span; ++column) {
            const unsigned old = line[column];
            line[column] = static_cast<std::uint16_t>(reds[old >> 11] | greens[(old >> 5) & 63u] | blues[old & 31u]);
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
