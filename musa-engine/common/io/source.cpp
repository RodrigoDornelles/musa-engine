#include "musa-engine/common/io/source.hpp"

#include <algorithm>

#include "musa-engine/common/io/files.hpp"

namespace musa {

Result<std::string> DirSource::read_text(const std::filesystem::path& relative_path) const {
    return musa::read_text(root_ / relative_path);
}

std::vector<std::filesystem::path> DirSource::list(const std::filesystem::path& relative_dir, std::string_view extension) const {
    std::vector<std::filesystem::path> found;
    std::error_code error;
    const std::filesystem::path base = root_ / relative_dir;
    std::filesystem::recursive_directory_iterator it{base, error};
    const std::filesystem::recursive_directory_iterator end;
    while (!error && it != end) {
        const auto& entry = *it;
        if (entry.path().filename().string().starts_with('.')) {
            if (entry.is_directory(error)) it.disable_recursion_pending();
            it.increment(error);
            continue;
        }
        if (entry.is_regular_file(error) && (extension.empty() || entry.path().extension().string() == extension)) {
            found.push_back((relative_dir / std::filesystem::relative(entry.path(), base)).lexically_normal());
        }
        it.increment(error);
    }
    std::sort(found.begin(), found.end(), [](const std::filesystem::path& a, const std::filesystem::path& b) { return a.generic_string() < b.generic_string(); });
    return found;
}

}
