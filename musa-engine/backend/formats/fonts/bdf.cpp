#include "musa-engine/backend/formats/fonts/bitmap_font.hpp"

#include <charconv>
#include <string_view>

namespace musa::assets {

namespace {

std::string_view next_line(std::string_view& text) {
    const std::size_t end = text.find('\n');
    std::string_view line = text.substr(0, end);
    text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.remove_suffix(1);
    return line;
}

std::string_view next_word(std::string_view& line) {
    const std::size_t first = line.find_first_not_of(" \t");
    if (first == std::string_view::npos) return line = {};
    line.remove_prefix(first);
    const std::size_t end = line.find_first_of(" \t");
    const std::string_view word = line.substr(0, end);
    line = end == std::string_view::npos ? std::string_view{} : line.substr(end);
    return word;
}

bool next_int(std::string_view& line, int& out) {
    const std::string_view word = next_word(line);
    if (word.empty()) return false;
    const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), out);
    return error == std::errc{} && end == word.data() + word.size() && out > -65536 && out < 0x200000;
}

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

}

Result<BitmapFont> parse_bdf(std::span<const std::uint8_t> bytes) {
    std::string_view text{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    if (!text.starts_with("STARTFONT")) return failure("not a BDF font");
    BitmapFont font;
    bool has_ascent = false, has_descent = false;
    int box_height = 0, box_y = 0;
    std::size_t pixels = 0;
    GlyphBitmap glyph;
    int encoding = -1;
    bool inside = false;
    while (!text.empty()) {
        std::string_view line = next_line(text);
        const std::string_view key = next_word(line);
        if (key == "FONTBOUNDINGBOX") {
            int width = 0, x = 0;
            if (!next_int(line, width) || !next_int(line, box_height) || !next_int(line, x) || !next_int(line, box_y)) return failure("bad FONTBOUNDINGBOX");
        } else if (key == "FONT_ASCENT") {
            has_ascent = next_int(line, font.ascent);
        } else if (key == "FONT_DESCENT") {
            has_descent = next_int(line, font.descent);
        } else if (key == "STARTCHAR") {
            glyph = {};
            encoding = -1;
            inside = true;
        } else if (key == "ENCODING") {
            if (!next_int(line, encoding)) return failure("bad ENCODING");
        } else if (key == "DWIDTH") {
            if (!next_int(line, glyph.advance)) return failure("bad DWIDTH");
        } else if (key == "BBX") {
            int y = 0;
            if (!next_int(line, glyph.width) || !next_int(line, glyph.height) || !next_int(line, glyph.left) || !next_int(line, y)) return failure("bad BBX");
            if (glyph.width < 0 || glyph.height < 0 || glyph.width > kMaxGlyphSide || glyph.height > kMaxGlyphSide) return failure("glyph is too large");
            glyph.top = y + glyph.height;
        } else if (key == "BITMAP" && inside) {
            pixels += static_cast<std::size_t>(glyph.width) * static_cast<std::size_t>(glyph.height);
            if (pixels > kMaxFontPixels) return failure("font is too large");
            glyph.alpha.assign(static_cast<std::size_t>(glyph.width) * static_cast<std::size_t>(glyph.height), 0);
            for (int y = 0; y < glyph.height; ++y) {
                const std::string_view row = next_line(text);
                if (row.size() < static_cast<std::size_t>((glyph.width + 7) / 8) * 2) return failure("short bitmap row");
                for (int x = 0; x < glyph.width; ++x) {
                    const int digit = hex_digit(row[static_cast<std::size_t>(x / 4)]);
                    if (digit < 0) return failure("bad bitmap row");
                    if (digit & (8 >> (x % 4))) glyph.alpha[static_cast<std::size_t>(y) * static_cast<std::size_t>(glyph.width) + static_cast<std::size_t>(x)] = 255;
                }
            }
        } else if (key == "ENDCHAR" && inside) {
            inside = false;
            if (encoding >= 0 && static_cast<std::uint32_t>(encoding) <= kMaxCodepoint) font.glyphs.insert_or_assign(static_cast<std::uint32_t>(encoding), std::move(glyph));
        }
    }
    if (!has_ascent) font.ascent = box_height + box_y;
    if (!has_descent) font.descent = -box_y;
    if (font.glyphs.empty()) return failure("BDF font has no glyphs");
    if (font.ascent + font.descent <= 0 || font.ascent + font.descent > kMaxGlyphSide) return failure("bad font height");
    return font;
}

}
