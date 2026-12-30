#include "musa-engine/backend/formats/fonts/bitmap_font.hpp"

#include "musa-engine/backend/formats/reader.hpp"

namespace musa::assets {

namespace {

constexpr std::uint32_t kPcfMagic = 0x70636601u;
constexpr std::uint32_t kAccelerators = 1u << 1;
constexpr std::uint32_t kMetrics = 1u << 2;
constexpr std::uint32_t kBitmaps = 1u << 3;
constexpr std::uint32_t kEncodings = 1u << 5;
constexpr std::uint32_t kBdfAccelerators = 1u << 8;
constexpr std::uint32_t kByteMsbFirst = 1u << 2;
constexpr std::uint32_t kBitMsbFirst = 1u << 3;
constexpr std::uint32_t kCompressedMetrics = 0x100u;

struct Table {
    std::size_t at = 0;
    std::uint32_t format = 0;
    bool big = false;
    bool found = false;
};

struct Metric {
    int left = 0, right = 0, advance = 0, ascent = 0, descent = 0;
};

Table find_table(Reader& in, std::uint32_t type) {
    const std::uint32_t count = in.u32(4, false);
    for (std::uint32_t i = 0; i < count && i < 64; ++i) {
        const std::size_t entry = 8 + static_cast<std::size_t>(i) * 16;
        if (in.u32(entry, false) != type) continue;
        Table table;
        table.at = in.u32(entry + 12, false);
        table.format = in.u32(table.at, false);
        table.big = (table.format & kByteMsbFirst) != 0;
        table.found = true;
        return table;
    }
    return {};
}

std::vector<Metric> read_metrics(Reader& in, const Table& table) {
    std::vector<Metric> metrics;
    const bool compressed = (table.format & 0xFFFFFF00u) == kCompressedMetrics;
    const std::size_t stride = compressed ? 5 : 12;
    const std::size_t first = table.at + (compressed ? 6 : 8);
    const std::uint32_t count = compressed ? in.u16(table.at + 4, table.big) : in.u32(table.at + 4, table.big);
    if (!in.ok || count > (in.bytes.size() - first) / stride) {
        in.ok = false;
        return metrics;
    }
    metrics.resize(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t at = first + i * stride;
        const auto value = [&](unsigned field) {
            return compressed ? static_cast<int>(in.u8(at + field)) - 0x80 : static_cast<int>(in.i16(at + field * 2, table.big));
        };
        metrics[i] = {value(0), value(1), value(2), value(3), value(4)};
    }
    return metrics;
}

}

Result<BitmapFont> parse_pcf(std::span<const std::uint8_t> bytes) {
    Reader in{bytes};
    if (in.u32(0, false) != kPcfMagic) return failure("not a PCF font");
    const Table metrics_table = find_table(in, kMetrics);
    const Table bitmap_table = find_table(in, kBitmaps);
    const Table encoding_table = find_table(in, kEncodings);
    Table accelerators = find_table(in, kBdfAccelerators);
    if (!accelerators.found) accelerators = find_table(in, kAccelerators);
    if (!metrics_table.found || !bitmap_table.found || !encoding_table.found || !accelerators.found) return failure("PCF font lacks a required table");

    BitmapFont font;
    font.ascent = static_cast<int>(in.u32(accelerators.at + 12, accelerators.big));
    font.descent = static_cast<int>(in.u32(accelerators.at + 16, accelerators.big));
    const std::vector<Metric> metrics = read_metrics(in, metrics_table);

    const std::uint32_t count = in.u32(bitmap_table.at + 4, bitmap_table.big);
    if (!in.ok || count != metrics.size()) return failure("PCF metrics and bitmaps disagree");
    const std::size_t offsets = bitmap_table.at + 8;
    const std::size_t data = offsets + static_cast<std::size_t>(count) * 4 + 16;
    const unsigned pad = 1u << (bitmap_table.format & 3u);
    const unsigned scan = 1u << ((bitmap_table.format >> 4) & 3u);
    const bool bit_msb = (bitmap_table.format & kBitMsbFirst) != 0;
    const std::size_t swap = bitmap_table.big != bit_msb ? scan - 1 : 0;

    const std::size_t table = encoding_table.at;
    const bool big = encoding_table.big;
    const int min_low = in.i16(table + 4, big), max_low = in.i16(table + 6, big);
    const int min_high = in.i16(table + 8, big), max_high = in.i16(table + 10, big);
    if (!in.ok || min_low < 0 || max_low > 255 || min_low > max_low || min_high < 0 || max_high > 255 || min_high > max_high) return failure("bad PCF encoding table");

    std::size_t pixels = 0;
    std::size_t entry = table + 14;
    for (int high = min_high; high <= max_high; ++high) {
        for (int low = min_low; low <= max_low; ++low, entry += 2) {
            const std::uint32_t index = in.u16(entry, big);
            if (!in.ok) return failure("truncated PCF encoding table");
            if (index >= metrics.size()) continue;
            const Metric& m = metrics[index];
            GlyphBitmap glyph;
            glyph.width = m.right - m.left;
            glyph.height = m.ascent + m.descent;
            glyph.left = m.left;
            glyph.top = m.ascent;
            glyph.advance = m.advance;
            if (glyph.width < 0 || glyph.height < 0 || glyph.width > kMaxGlyphSide || glyph.height > kMaxGlyphSide) return failure("glyph is too large");
            pixels += static_cast<std::size_t>(glyph.width) * static_cast<std::size_t>(glyph.height);
            if (pixels > kMaxFontPixels) return failure("font is too large");
            glyph.alpha.assign(static_cast<std::size_t>(glyph.width) * static_cast<std::size_t>(glyph.height), 0);
            const std::size_t stride = (static_cast<std::size_t>(glyph.width) + pad * 8 - 1) / (pad * 8) * pad;
            const std::size_t start = data + in.u32(offsets + static_cast<std::size_t>(index) * 4, bitmap_table.big);
            for (int y = 0; y < glyph.height; ++y) {
                const std::size_t row = start + static_cast<std::size_t>(y) * stride;
                for (int x = 0; x < glyph.width; ++x) {
                    const std::uint8_t byte = in.u8(row + (static_cast<std::size_t>(x / 8) ^ swap));
                    const unsigned mask = bit_msb ? 0x80u >> (x % 8) : 1u << (x % 8);
                    if (byte & mask) glyph.alpha[static_cast<std::size_t>(y) * static_cast<std::size_t>(glyph.width) + static_cast<std::size_t>(x)] = 255;
                }
            }
            if (!in.ok) return failure("truncated PCF bitmaps");
            font.glyphs.insert_or_assign(static_cast<std::uint32_t>((high << 8) | low), std::move(glyph));
        }
    }
    if (font.glyphs.empty()) return failure("PCF font has no glyphs");
    if (font.ascent < -kMaxGlyphSide || font.ascent > kMaxGlyphSide || font.descent < -kMaxGlyphSide || font.descent > kMaxGlyphSide || font.ascent + font.descent <= 0) return failure("bad font height");
    return font;
}

}
