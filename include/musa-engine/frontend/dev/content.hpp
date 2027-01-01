#pragma once

#include <filesystem>
#include <memory>
#include <vector>

#include "musa-engine/common/io/files.hpp"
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
    friend Result<Content> open_content(const std::filesystem::path& input);

    std::filesystem::path entry_;
    std::vector<std::shared_ptr<const Volume>> mounted_;
};

Result<Content> open_content(const std::filesystem::path& input);

}
