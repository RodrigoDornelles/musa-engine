#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "musa-engine/common/result/result.hpp"

namespace musa {

class Stream {
public:
    virtual ~Stream() = default;
    virtual std::uint64_t size() const = 0;
    virtual std::uint64_t tell() const = 0;
    virtual bool direct() const = 0;
    virtual Result<std::size_t> read(std::span<std::uint8_t> out) = 0;
    virtual Result<void> seek(std::uint64_t offset) = 0;
};

class Volume {
public:
    virtual ~Volume() = default;
    virtual bool contains(const std::string& name) const = 0;
    virtual std::vector<std::string> names() const = 0;
    virtual Result<std::vector<std::uint8_t>> read(const std::string& name) const = 0;
    virtual Result<std::unique_ptr<Stream>> open(const std::string& name) const = 0;
};

void mount(const std::filesystem::path& prefix, std::shared_ptr<const Volume> volume);
void unmount(const Volume* volume);

bool file_exists(const std::filesystem::path& path);
bool directory_exists(const std::filesystem::path& path);
std::optional<std::vector<std::string>> mounted_files(const std::filesystem::path& directory);

Result<std::unique_ptr<Stream>> open_file(const std::filesystem::path& path);
Result<std::vector<std::uint8_t>> read_file(const std::filesystem::path& path);
Result<std::string> read_text(const std::filesystem::path& path);

}
