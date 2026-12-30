#pragma once

#include <filesystem>
#include <vector>

#include "musa-engine/common/result/result.hpp"

namespace musa::game {

class Content {
public:
    Content() = default;
    Content(Content&&) = default;
    Content& operator=(Content&&) = delete;
    ~Content();

    const std::filesystem::path& entry() const { return entry_; }

private:
    friend Result<Content> open_content(const std::filesystem::path& input, const std::filesystem::path& scratch);

    std::filesystem::path entry_;
    std::vector<std::filesystem::path> unpacked_;
};

Result<Content> open_content(const std::filesystem::path& input, const std::filesystem::path& scratch);

}
