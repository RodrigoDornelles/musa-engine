#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "musa-engine/common/result/result.hpp"

namespace musa {

class Source {
public:
    virtual ~Source() = default;
    virtual Result<std::string> read_text(const std::filesystem::path& relative_path) const = 0;
    virtual std::vector<std::filesystem::path> list(const std::filesystem::path& relative_dir, std::string_view extension) const = 0;
};

class DirSource final : public Source {
public:
    explicit DirSource(std::filesystem::path root) : root_{std::move(root)} {}

    Result<std::string> read_text(const std::filesystem::path& relative_path) const override;
    std::vector<std::filesystem::path> list(const std::filesystem::path& relative_dir, std::string_view extension) const override;

private:
    std::filesystem::path root_;
};

}
