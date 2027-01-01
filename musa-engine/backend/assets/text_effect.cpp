#include "musa-engine/backend/assets/text_effect.hpp"

#include <algorithm>
#include <climits>
#include <cmath>

#include "musa-engine/backend/assets/text.hpp"

namespace musa::assets {

namespace {

constexpr std::uint32_t kSolid = 0x80000000u;
constexpr std::uint32_t kPairs = 0x00FF00FFu;

std::uint32_t pack_rgba(unsigned r, unsigned g, unsigned b, unsigned a) { return r | g << 8 | b << 16 | static_cast<std::uint32_t>(a) << 24; }

std::uint32_t over_255(std::uint32_t lanes) { return ((lanes + ((lanes >> 8) & kPairs)) >> 8) & kPairs; }

template <class T>
void fit(std::vector<T>& values) {
    values = std::vector<T>(values.begin(), values.end());
}

template <class Run>
void for_each_run(const Library& library, std::span<const GlyphQuad> quads, Run run) {
    for (const GlyphQuad& quad : quads) {
        const TextureData* atlas = library.texture(quad.texture);
        if (!atlas) continue;
        const int u = static_cast<int>(std::lround(quad.u0 * kAtlasSize)), v = static_cast<int>(std::lround(quad.v0 * kAtlasSize));
        const int width = static_cast<int>(std::lround((quad.u1 - quad.u0) * kAtlasSize)), height = static_cast<int>(std::lround((quad.v1 - quad.v0) * kAtlasSize));
        if (width <= 0 || height <= 0) continue;
        const int scale = std::max(1, static_cast<int>(std::lround(quad.width / static_cast<float>(width))));
        const int left = static_cast<int>(quad.x), top = static_cast<int>(quad.y);
        for (int row = 0; row < height; ++row) {
            const std::uint8_t* line = &atlas->bytes[static_cast<std::size_t>(v + row) * kAtlasSize + static_cast<std::size_t>(u)];
            for (int column = 0, end = 0; column < width; column = end) {
                const std::uint8_t coverage = line[column];
                for (end = column + 1; end < width && line[end] == coverage;) ++end;
                if (coverage) run(left + column * scale, top + row * scale, (end - column) * scale, scale, static_cast<unsigned>(coverage));
            }
        }
    }
}

}

void draw_glyphs(const Library& library, TextureData& target, std::span<const GlyphQuad> quads, int dx, int dy, const TextColor& color) {
    for_each_run(library, quads, [&](int x, int y, int w, int h, unsigned coverage) {
        target.blend(x + dx, y + dy, w, h, color[0], color[1], color[2], (coverage * color[3] + 127) / 255);
    });
}

std::optional<ComposedText> compose_text(const Library& library, std::span<const GlyphQuad> quads, std::span<const TextLayer> layers, const TextColor& color) {
    ComposedText out;
    if (quads.empty()) return out;

    int left = INT_MAX, top = INT_MAX, right = INT_MIN, bottom = INT_MIN;
    for (const GlyphQuad& quad : quads) {
        left = std::min(left, static_cast<int>(quad.x));
        top = std::min(top, static_cast<int>(quad.y));
        right = std::max(right, static_cast<int>(quad.x) + static_cast<int>(std::ceil(quad.width)));
        bottom = std::max(bottom, static_cast<int>(quad.y) + static_cast<int>(std::ceil(quad.height)));
    }
    int low_x = 0, low_y = 0, high_x = 0, high_y = 0;
    for (const TextLayer& layer : layers) {
        low_x = std::min(low_x, layer.dx);
        low_y = std::min(low_y, layer.dy);
        high_x = std::max(high_x, layer.dx);
        high_y = std::max(high_y, layer.dy);
    }
    left += low_x;
    top += low_y;
    const long long width = static_cast<long long>(right) + high_x - left;
    const long long height = static_cast<long long>(bottom) + high_y - top;
    if (width <= 0 || height <= 0) return out;
    if (width > 0xFFFF || height > 0xFFFF || width * height > kMaxComposedPixels) return std::nullopt;

    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width * height));
    const auto paint = [&](int dx, int dy, const TextColor& ink) {
        const std::uint32_t solid = pack_rgba(ink[0], ink[1], ink[2], 255);
        for_each_run(library, quads, [&](int x, int y, int w, int h, unsigned coverage) {
            const unsigned a = (coverage * ink[3] + 127) / 255;
            if (!a) return;
            const std::uint32_t low = (solid & kPairs) * a + 0x00800080u, high = ((solid >> 8) & kPairs) * a + 0x00800080u;
            for (int row = y + dy - top, end = row + h; row < end; ++row) {
                std::uint32_t* pixel = &pixels[static_cast<std::size_t>(row) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x + dx - left)];
                if (a == 255) {
                    std::fill_n(pixel, w, solid);
                    continue;
                }
                for (int column = 0; column < w; ++column) {
                    const std::uint32_t under = pixel[column];
                    pixel[column] = over_255(low + (under & kPairs) * (255 - a)) | over_255(high + ((under >> 8) & kPairs) * (255 - a)) << 8;
                }
            }
        });
    };
    for (const TextLayer& layer : layers) paint(layer.dx, layer.dy, layer.color);
    paint(0, 0, color);

    out.left_ = left;
    out.top_ = top;
    out.rows_.reserve(static_cast<std::size_t>(height) + 1);
    const std::uint32_t* line = pixels.data();
    for (int row = 0; row < height; ++row, line += width) {
        out.rows_.push_back(static_cast<std::uint32_t>(out.spans_.size()));
        for (int column = 0, end = 0; column < width; column = end) {
            const unsigned alpha = line[column] >> 24;
            end = column + 1;
            if (!alpha) continue;
            const bool solid = alpha == 255;
            while (end < width && (solid ? line[end] >> 24 == 255 : (line[end] >> 24) - 1u < 254u)) ++end;
            const std::size_t offset = solid ? out.solid_.size() : out.mixed_.size();
            if (solid) {
                for (int i = column; i < end; ++i) out.solid_.push_back(pack_rgb565(line[i] & 255u, (line[i] >> 8) & 255u, (line[i] >> 16) & 255u));
            } else {
                out.mixed_.insert(out.mixed_.end(), line + column, line + end);
            }
            out.spans_.push_back({static_cast<std::uint16_t>(column), static_cast<std::uint16_t>(end - column), static_cast<std::uint32_t>(offset) | (solid ? kSolid : 0)});
        }
    }
    out.rows_.push_back(static_cast<std::uint32_t>(out.spans_.size()));
    fit(out.spans_);
    fit(out.solid_);
    fit(out.mixed_);
    return out;
}

void ComposedText::blit(TextureData& target, int x, int y) const {
    if (target.format != PixelFormat::Rgb565 || rows_.empty()) return;
    const int origin_x = x + left_, origin_y = y + top_;
    const int first = std::max(0, -origin_y);
    const int last = std::min(static_cast<int>(rows_.size()) - 1, target.height - origin_y);
    auto* base = reinterpret_cast<std::uint16_t*>(target.bytes.data());
    for (int row = first; row < last; ++row) {
        std::uint16_t* line = base + static_cast<std::size_t>(origin_y + row) * static_cast<std::size_t>(target.width);
        for (std::uint32_t i = rows_[static_cast<std::size_t>(row)]; i < rows_[static_cast<std::size_t>(row) + 1]; ++i) {
            const Span& span = spans_[i];
            const int start = origin_x + span.x;
            const int from = std::max(start, 0), to = std::min(start + span.length, target.width);
            if (from >= to) continue;
            const std::size_t offset = (span.offset & ~kSolid) + static_cast<std::size_t>(from - start);
            if (span.offset & kSolid) {
                std::copy_n(solid_.data() + offset, to - from, line + from);
                continue;
            }
            const std::uint32_t* source = mixed_.data() + offset;
            for (int column = from; column < to; ++column) {
                const std::uint32_t over = *source++;
                const unsigned keep = 255 - (over >> 24);
                const unsigned old = line[column];
                const unsigned r = old >> 11, g = (old >> 5) & 63u, b = old & 31u;
                line[column] = pack_rgb565((over & 255u) + (((r << 3) | (r >> 2)) * keep + 127) / 255,
                                           ((over >> 8) & 255u) + (((g << 2) | (g >> 4)) * keep + 127) / 255,
                                           ((over >> 16) & 255u) + (((b << 3) | (b >> 2)) * keep + 127) / 255);
            }
        }
    }
}

std::size_t ComposedText::bytes() const {
    return rows_.capacity() * sizeof(std::uint32_t) + spans_.capacity() * sizeof(Span) + solid_.capacity() * sizeof(std::uint16_t) + mixed_.capacity() * sizeof(std::uint32_t);
}

}
