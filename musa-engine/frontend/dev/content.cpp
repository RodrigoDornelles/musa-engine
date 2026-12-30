#include "musa-engine/frontend/dev/content.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <string>

#include "musa-engine/backend/formats/archive/zip.hpp"
#include "musa-engine/common/io/files.hpp"
#include "musa-engine/common/io/source.hpp"

namespace musa::game {

namespace {

std::string extension_of(const std::filesystem::path& path) {
    std::string extension = path.extension().string();
    for (char& c : extension) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return extension;
}

std::vector<std::string> read_steps(std::string_view text) {
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
    std::vector<std::string> steps;
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        const std::size_t first = line.find_first_not_of(" \t\r");
        if (first == std::string_view::npos || line[first] == '#') continue;
        std::string step{line.substr(first, line.find_last_not_of(" \t\r") - first + 1)};
        std::replace(step.begin(), step.end(), '\\', '/');
        steps.push_back(std::move(step));
    }
    return steps;
}

Result<std::filesystem::path> find_manifest(const std::filesystem::path& dir) {
    std::vector<std::filesystem::path> found;
    std::ptrdiff_t best = 0;
    for (const auto& file : DirSource{dir}.list({}, ".toml")) {
        if (file.filename() != "musa.toml" || *file.begin() == "__MACOSX") continue;
        const std::ptrdiff_t depth = std::distance(file.begin(), file.end());
        if (!found.empty() && depth > best) continue;
        if (depth < best) found.clear();
        best = depth;
        found.push_back(file);
    }
    if (found.empty()) return failure("no musa.toml found");
    if (found.size() == 1) return dir / found.front();
    std::string message = "more than one game found, pick one with a .txt:";
    for (const auto& file : found) message += " " + file.generic_string();
    return failure(message);
}

}

Content::~Content() {
    std::error_code ignored;
    for (const auto& dir : unpacked_) std::filesystem::remove_all(dir, ignored);
}

Result<Content> open_content(const std::filesystem::path& input, const std::filesystem::path& scratch) {
    Content content;
    const std::string kind = extension_of(input);
    if (kind != ".zip" && kind != ".txt") {
        content.entry_ = input;
        return content;
    }

    std::vector<std::string> steps;
    if (kind == ".txt") {
        auto text = read_text(input);
        if (!text) return std::unexpected{text.error()};
        steps = read_steps(*text);
        if (steps.empty()) return failure(input.string() + ": no path inside");
    } else {
        steps.push_back(input.filename().string());
    }

    std::filesystem::path current = input.parent_path();
    bool inside_zip = false;
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const std::filesystem::path step{steps[i]};
        if (inside_zip) {
            const bool escapes = step.has_root_path() || std::find(step.begin(), step.end(), "..") != step.end();
            if (escapes) return failure("path cannot leave the zip: " + steps[i]);
        }
        const std::filesystem::path target = current / step;
        const std::string extension = extension_of(target);
        std::error_code error;
        if (std::filesystem::is_directory(target, error)) {
            current = target;
        } else if (!std::filesystem::is_regular_file(target, error)) {
            return failure("not found: " + steps[i]);
        } else if (extension == ".zip") {
            const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
            const std::filesystem::path unpacked = scratch / (std::to_string(stamp) + "-" + std::to_string(i));
            content.unpacked_.push_back(unpacked);
            current = unpacked / target.stem();
            std::filesystem::create_directories(current, error);
            if (error) return failure("cannot create " + current.string());
            if (auto ok = assets::extract_zip(target, current); !ok) return std::unexpected{ok.error()};
            inside_zip = true;
        } else if (extension == ".toml" || extension == ".wren") {
            if (i + 1 != steps.size()) return failure("nothing can come after " + steps[i]);
            content.entry_ = target;
            return content;
        } else {
            return failure("expected a folder, .zip, .toml or .wren: " + steps[i]);
        }
    }

    auto manifest = find_manifest(current);
    if (!manifest) return std::unexpected{manifest.error()};
    content.entry_ = std::move(*manifest);
    return content;
}

}
