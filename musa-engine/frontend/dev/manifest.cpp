#include "musa-engine/frontend/dev/manifest.hpp"

#include <charconv>

#include "musa-engine/common/io/files.hpp"
#include "musa-engine/common/text/toml.hpp"

namespace musa::game {

namespace {

constexpr unsigned kMinSide = 64;
constexpr unsigned kMaxSide = 4096;

bool parse_resolution(const std::string& text, unsigned& width, unsigned& height) {
    const std::size_t x = text.find('x');
    if (x == std::string::npos) return false;
    unsigned w = 0, h = 0;
    const char* end = text.data() + text.size();
    const auto first = std::from_chars(text.data(), text.data() + x, w);
    const auto second = std::from_chars(text.data() + x + 1, end, h);
    if (first.ec != std::errc{} || second.ec != std::errc{} || second.ptr != end || first.ptr != text.data() + x) return false;
    if (w < kMinSide || h < kMinSide || w > kMaxSide || h > kMaxSide) return false;
    width = w;
    height = h;
    return true;
}

}

Result<Manifest> load_manifest(const std::filesystem::path& entry) {
    Manifest manifest;
    const std::filesystem::path root = entry.parent_path();
    manifest.root = root;
    manifest.name = root.filename().string();

    if (entry.extension() == ".wren") {
        manifest.script = entry;
        return manifest;
    }

    auto text = read_text(entry);
    if (!text) return std::unexpected{text.error()};

    std::string game;
    for (const TomlEntry& item : parse_toml(*text)) {
        if (item.table == "musa.options" && item.key == "game") game = item.value;
        else if (item.table == "musa.options" && item.key == "name") manifest.name = item.value;
        else if (item.table == "core.options") manifest.core_options[item.key] = item.value;
    }
    if (game.empty()) return failure(entry.string() + ": [musa.options] needs game=\"script.wren\"");
    manifest.script = root / game;

    if (const auto found = manifest.core_options.find("musa-resolution"); found != manifest.core_options.end()) {
        if (!parse_resolution(found->second, manifest.width, manifest.height)) {
            return failure(entry.string() + ": musa-resolution must look like \"1280x720\" (" + std::to_string(kMinSide) + ".." + std::to_string(kMaxSide) + ")");
        }
    }
    if (const auto found = manifest.core_options.find("musa-filter"); found != manifest.core_options.end()) {
        if (found->second != "bilinear" && found->second != "nearest") return failure(entry.string() + ": musa-filter must be bilinear or nearest");
        manifest.filter = found->second;
    }
    if (const auto found = manifest.core_options.find("musa-color"); found != manifest.core_options.end()) {
        if (found->second != "32bpp" && found->second != "16bpp") return failure(entry.string() + ": musa-color must be 32bpp or 16bpp");
        manifest.color = found->second;
    }
    if (const auto found = manifest.core_options.find("musa-workers"); found != manifest.core_options.end()) {
        unsigned count = 0;
        const char* end = found->second.data() + found->second.size();
        const auto parsed = std::from_chars(found->second.data(), end, count);
        if (parsed.ec != std::errc{} || parsed.ptr != end || count > 8) return failure(entry.string() + ": musa-workers must be 0..8");
        manifest.workers = count;
    }
    if (const auto found = manifest.core_options.find("musa-hot-reload"); found != manifest.core_options.end()) manifest.hot_reload = found->second == "enabled" || found->second == "true";
    return manifest;
}

}
