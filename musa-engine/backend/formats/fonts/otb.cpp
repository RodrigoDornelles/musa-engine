#include "musa-engine/backend/formats/fonts/bitmap_font.hpp"

#include <algorithm>
#include <map>

#include "musa-engine/backend/formats/reader.hpp"

namespace musa::assets {

namespace {

constexpr std::uint32_t tag(char a, char b, char c, char d) {
    return (static_cast<std::uint32_t>(a) << 24) | (static_cast<std::uint32_t>(b) << 16) | (static_cast<std::uint32_t>(c) << 8) | static_cast<std::uint32_t>(d);
}

struct Metrics {
    int height = 0, width = 0, left = 0, top = 0, advance = 0;
};

struct Location {
    std::size_t at = 0;
    unsigned format = 0;
    Metrics shared;
};

std::size_t find_table(Reader& in, std::uint32_t wanted) {
    const unsigned count = in.u16(4);
    for (unsigned i = 0; i < count; ++i) {
        const std::size_t record = 12 + static_cast<std::size_t>(i) * 16;
        if (in.u32(record) == wanted) return in.u32(record + 8);
    }
    return 0;
}

std::map<std::uint32_t, std::uint32_t> read_cmap(Reader& in, std::size_t cmap) {
    std::map<std::uint32_t, std::uint32_t> map;
    const unsigned count = in.u16(cmap + 2);
    std::size_t chosen = 0;
    unsigned chosen_format = 0;
    for (unsigned i = 0; i < count && in.ok; ++i) {
        const std::size_t record = cmap + 4 + static_cast<std::size_t>(i) * 8;
        const unsigned platform = in.u16(record), encoding = in.u16(record + 2);
        const bool unicode = platform == 0 || (platform == 3 && (encoding == 1 || encoding == 10));
        const std::size_t at = cmap + in.u32(record + 4);
        const unsigned format = in.u16(at);
        if (!unicode || (format != 4 && format != 12) || format <= chosen_format) continue;
        chosen = at;
        chosen_format = format;
    }
    if (chosen_format == 12) {
        const std::uint32_t groups = in.u32(chosen + 12);
        for (std::uint32_t g = 0; g < groups && in.ok && map.size() < 0x20000; ++g) {
            const std::size_t at = chosen + 16 + static_cast<std::size_t>(g) * 12;
            const std::uint32_t first = in.u32(at), last = in.u32(at + 4), glyph = in.u32(at + 8);
            for (std::uint32_t c = first; c <= last && c <= kMaxCodepoint && map.size() < 0x20000; ++c) map[c] = glyph + (c - first);
        }
    } else if (chosen_format == 4) {
        const unsigned segments = in.u16(chosen + 6) / 2;
        const std::size_t ends = chosen + 14;
        const std::size_t starts = ends + segments * 2 + 2;
        const std::size_t deltas = starts + segments * 2;
        const std::size_t ranges = deltas + segments * 2;
        for (unsigned s = 0; s < segments && in.ok && map.size() < 0x20000; ++s) {
            const std::uint32_t first = in.u16(starts + s * 2), last = in.u16(ends + s * 2);
            const std::uint16_t delta = in.u16(deltas + s * 2), range = in.u16(ranges + s * 2);
            for (std::uint32_t c = first; c <= last && c < 0xFFFF && map.size() < 0x20000; ++c) {
                std::uint16_t glyph = static_cast<std::uint16_t>(c);
                if (range) {
                    glyph = in.u16(ranges + s * 2 + range + (c - first) * 2);
                    if (!glyph) continue;
                }
                glyph = static_cast<std::uint16_t>(glyph + delta);
                if (glyph) map[c] = glyph;
            }
        }
    }
    return map;
}

Metrics read_metrics(Reader& in, std::size_t at) {
    return {in.u8(at), in.u8(at + 1), in.i8(at + 2), in.i8(at + 3), in.u8(at + 4)};
}

std::map<std::uint32_t, Location> read_locations(Reader& in, std::size_t eblc, std::size_t ebdt, std::size_t record) {
    std::map<std::uint32_t, Location> locations;
    const std::size_t array = eblc + in.u32(record);
    const std::uint32_t tables = in.u32(record + 8);
    for (std::uint32_t t = 0; t < tables && in.ok && locations.size() < 0x20000; ++t) {
        const std::size_t item = array + static_cast<std::size_t>(t) * 8;
        const std::uint32_t first = in.u16(item), last = in.u16(item + 2);
        const std::size_t sub = array + in.u32(item + 4);
        const unsigned index_format = in.u16(sub), image_format = in.u16(sub + 2);
        const std::size_t data = ebdt + in.u32(sub + 4);
        if (!in.ok || last < first) break;
        if (index_format == 1 || index_format == 3) {
            const unsigned size = index_format == 1 ? 4 : 2;
            for (std::uint32_t g = first; g <= last && in.ok; ++g) {
                const std::size_t at = sub + 8 + static_cast<std::size_t>(g - first) * size;
                const std::uint32_t begin = in.read(at, size, true), end = in.read(at + size, size, true);
                if (end > begin) locations[g] = {data + begin, image_format, {}};
            }
        } else if (index_format == 4) {
            const std::uint32_t count = in.u32(sub + 8);
            for (std::uint32_t i = 0; i < count && i < 0x10000 && in.ok; ++i) {
                const std::size_t at = sub + 12 + static_cast<std::size_t>(i) * 4;
                const std::uint32_t glyph = in.u16(at), begin = in.u16(at + 2), end = in.u16(at + 6);
                if (end > begin) locations[glyph] = {data + begin, image_format, {}};
            }
        } else if (index_format == 2 || index_format == 5) {
            const std::uint32_t size = in.u32(sub + 8);
            const Metrics shared = read_metrics(in, sub + 12);
            if (index_format == 2) {
                for (std::uint32_t g = first; g <= last && in.ok; ++g) locations[g] = {data + static_cast<std::size_t>(g - first) * size, image_format, shared};
            } else {
                const std::uint32_t count = in.u32(sub + 20);
                for (std::uint32_t i = 0; i < count && i < 0x10000 && in.ok; ++i) locations[in.u16(sub + 24 + static_cast<std::size_t>(i) * 2)] = {data + static_cast<std::size_t>(i) * size, image_format, shared};
            }
        }
    }
    return locations;
}

bool read_glyph(Reader& in, const Location& location, unsigned depth, GlyphBitmap& glyph) {
    Metrics metrics = location.shared;
    std::size_t at = location.at;
    bool byte_aligned = false;
    switch (location.format) {
        case 1: case 2: metrics = read_metrics(in, at); at += 5; byte_aligned = location.format == 1; break;
        case 6: case 7: metrics = read_metrics(in, at); at += 8; byte_aligned = location.format == 6; break;
        case 5: break;
        default: return false;
    }
    if (!in.ok) return false;
    glyph.width = metrics.width;
    glyph.height = metrics.height;
    glyph.left = metrics.left;
    glyph.top = metrics.top;
    glyph.advance = metrics.advance;
    glyph.alpha.assign(static_cast<std::size_t>(glyph.width) * static_cast<std::size_t>(glyph.height), 0);
    const unsigned highest = (1u << depth) - 1;
    const std::size_t row_bits = static_cast<std::size_t>(glyph.width) * depth;
    const std::size_t stride = byte_aligned ? (row_bits + 7) / 8 * 8 : row_bits;
    for (int y = 0; y < glyph.height; ++y) {
        for (int x = 0; x < glyph.width; ++x) {
            const std::size_t bit = static_cast<std::size_t>(y) * stride + static_cast<std::size_t>(x) * depth;
            const unsigned value = (in.u8(at + bit / 8) >> (8 - depth - bit % 8)) & highest;
            glyph.alpha[static_cast<std::size_t>(y) * static_cast<std::size_t>(glyph.width) + static_cast<std::size_t>(x)] = static_cast<std::uint8_t>(value * 255 / highest);
        }
    }
    return in.ok;
}

}

Result<std::vector<BitmapFont>> parse_otb(std::span<const std::uint8_t> bytes) {
    Reader in{bytes};
    const std::size_t eblc = find_table(in, tag('E', 'B', 'L', 'C'));
    const std::size_t ebdt = find_table(in, tag('E', 'B', 'D', 'T'));
    const std::size_t cmap = find_table(in, tag('c', 'm', 'a', 'p'));
    if (!in.ok || !eblc || !ebdt || !cmap) return failure("not an OTB font");
    const auto codepoints = read_cmap(in, cmap);
    const std::uint32_t strikes = std::min<std::uint32_t>(in.u32(eblc + 4), 32);

    std::vector<BitmapFont> fonts;
    std::size_t pixels = 0;
    for (std::uint32_t s = 0; s < strikes && in.ok; ++s) {
        const std::size_t record = eblc + 8 + static_cast<std::size_t>(s) * 48;
        const unsigned ppem = in.u8(record + 45), depth = in.u8(record + 46);
        if (depth != 1 && depth != 2 && depth != 4 && depth != 8) continue;
        BitmapFont font;
        font.ascent = in.i8(record + 16);
        font.descent = -in.i8(record + 17);
        if (font.ascent + font.descent <= 0) {
            font.ascent = static_cast<int>(ppem);
            font.descent = 0;
        }
        const auto locations = read_locations(in, eblc, ebdt, record);
        for (const auto& [codepoint, index] : codepoints) {
            const auto found = locations.find(index);
            if (found == locations.end()) continue;
            GlyphBitmap glyph;
            if (!read_glyph(in, found->second, depth, glyph)) {
                if (!in.ok) return failure("truncated OTB font");
                continue;
            }
            pixels += glyph.alpha.size();
            if (pixels > kMaxFontPixels) return failure("font is too large");
            font.glyphs.emplace(codepoint, std::move(glyph));
        }
        if (!font.glyphs.empty()) fonts.push_back(std::move(font));
    }
    if (!in.ok) return failure("truncated OTB font");
    if (fonts.empty()) return failure("OTB font has no readable bitmap strikes");
    return fonts;
}

}
