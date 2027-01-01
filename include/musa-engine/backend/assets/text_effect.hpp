#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "musa-engine/backend/assets/library.hpp"

namespace musa::assets {

inline constexpr int kMaxComposedPixels = 256 * 1024;

using TextColor = std::array<std::uint8_t, 4>;

struct TextLayer {
    int dx = 0;
    int dy = 0;
    TextColor color{};
};

struct GlyphQuad {
    TextureId texture = 0;
    float x = 0, y = 0, width = 0, height = 0;
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
};

class ComposedText {
public:
    void blit(TextureData& target, int x, int y) const;
    std::size_t bytes() const;

private:
    friend std::optional<ComposedText> compose_text(const Library&, std::span<const GlyphQuad>, std::span<const TextLayer>, const TextColor&);

    struct Span {
        std::uint16_t x = 0;
        std::uint16_t length = 0;
        std::uint32_t offset = 0;
    };

    int left_ = 0;
    int top_ = 0;
    std::vector<std::uint32_t> rows_;
    std::vector<Span> spans_;
    std::vector<std::uint16_t> solid_;
    std::vector<std::uint32_t> mixed_;
};

void draw_glyphs(const Library& library, TextureData& target, std::span<const GlyphQuad> quads, int dx, int dy, const TextColor& color);
std::optional<ComposedText> compose_text(const Library& library, std::span<const GlyphQuad> quads, std::span<const TextLayer> layers, const TextColor& color);

}
