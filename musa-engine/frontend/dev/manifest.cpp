#include "musa-engine/frontend/dev/manifest.hpp"

#include <algorithm>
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

constexpr std::size_t kMinWrenMemory = 1024 * 1024;
constexpr std::size_t kMaxWrenMemory = 32 * 1024 * 1024;

bool parse_size(const std::string& text, std::size_t& out) {
    std::string digits = text;
    std::size_t scale = 1;
    if (digits.size() > 1 && (digits.back() == 'b' || digits.back() == 'B')) digits.pop_back();
    if (!digits.empty() && (digits.back() == 'k' || digits.back() == 'K' || digits.back() == 'm' || digits.back() == 'M')) {
        scale = digits.back() == 'k' || digits.back() == 'K' ? 1024 : 1024 * 1024;
        digits.pop_back();
    }
    std::size_t value = 0;
    const char* end = digits.data() + digits.size();
    const auto parsed = std::from_chars(digits.data(), end, value);
    if (digits.empty() || parsed.ec != std::errc{} || parsed.ptr != end || value == 0 || value > (std::size_t{1} << 30) / scale) return false;
    out = value * scale;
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
    std::string scene;
    std::string capacity;
    std::string use_fm;
    std::string soundfont;
    bool has_capacity = false;
    for (const TomlEntry& item : parse_toml(*text)) {
        if (item.table == "musa.options" && item.key == "game") game = item.value;
        else if (item.table == "musa.options" && item.key == "scene") scene = item.value;
        else if (item.table == "musa.options" && item.key == "capacity") return failure(entry.string() + ": capacity is now [memory] state-size");
        else if (item.table == "memory" && item.key == "state-size") capacity = item.value, has_capacity = true;
        else if (item.table == "musa.options" && item.key == "name") manifest.name = item.value;
        else if (item.table == "musa.options" && item.key == "audio_use_fm") use_fm = item.value;
        else if (item.table == "musa.options" && item.key == "soundfont") soundfont = item.value;
        else if (item.table == "core.options") manifest.core_options[item.key] = item.value;
        else if (item.table == "memory" && item.key == "arena-wren") {
            if (!parse_size(item.value, manifest.wren_memory) || manifest.wren_memory < kMinWrenMemory || manifest.wren_memory > kMaxWrenMemory) {
                return failure(entry.string() + ": memory arena-wren must be between 1MB and 32MB (e.g. \"5MB\" or \"8192KB\")");
            }
        }
    }
    if (!scene.empty()) {
        const std::size_t colon = scene.rfind(':');
        if (colon == std::string::npos || colon == 0 || colon + 1 >= scene.size()) return failure(entry.string() + ": scene must look like \"scene/main.wren:ClassName\"");
        std::filesystem::path file{scene.substr(0, colon)};
        if (file.extension() != ".wren") return failure(entry.string() + ": scene file must end in .wren");
        manifest.scene_class = scene.substr(colon + 1);
        manifest.script = root / file;
        manifest.scene_module = file.replace_extension().generic_string();
    } else if (!game.empty()) {
        manifest.script = root / game;
    } else {
        return failure(entry.string() + ": [musa.options] needs scene=\"scene/main.wren:ClassName\" or game=\"script.wren\"");
    }

    if (!use_fm.empty()) {
        if (use_fm != "true" && use_fm != "false") return failure(entry.string() + ": audio_use_fm must be true or false");
        manifest.audio_use_fm = use_fm == "true";
    }
    if (!soundfont.empty()) {
        const std::filesystem::path file{soundfont};
        if (file.has_root_path() || std::find(file.begin(), file.end(), "..") != file.end()) return failure(entry.string() + ": soundfont must be inside the game folder");
        if (manifest.audio_use_fm) return failure(entry.string() + ": soundfont cannot be used with audio_use_fm");
        manifest.soundfont = root / file;
    }

    if (has_capacity) {
        if (!parse_size(capacity, manifest.capacity)) return failure(entry.string() + ": memory state-size must be a positive size (e.g. 4096 or \"64KB\")");
    }
    if (const auto found = manifest.core_options.find("musa-resolution"); found != manifest.core_options.end()) {
        if (!parse_resolution(found->second, manifest.width, manifest.height)) {
            return failure(entry.string() + ": musa-resolution must look like \"1280x720\" (" + std::to_string(kMinSide) + ".." + std::to_string(kMaxSide) + ")");
        }
    }
    if (const auto found = manifest.core_options.find("musa-filter"); found != manifest.core_options.end()) {
        if (found->second != "bilinear" && found->second != "nearest") return failure(entry.string() + ": musa-filter must be bilinear or nearest");
        manifest.filter = found->second;
    }
    if (const auto found = manifest.core_options.find("musa-quality"); found != manifest.core_options.end()) {
        if (found->second != "auto" && found->second != "low" && found->second != "high") return failure(entry.string() + ": musa-quality must be auto, low or high");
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
    if (const auto found = manifest.core_options.find("musa-environment"); found != manifest.core_options.end()) {
        if (found->second != "production" && found->second != "development") return failure(entry.string() + ": musa-environment must be production or development");
        manifest.development = found->second == "development";
    }
    return manifest;
}

}
