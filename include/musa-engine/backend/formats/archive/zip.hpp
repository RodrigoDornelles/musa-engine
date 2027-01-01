#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "musa-engine/common/io/files.hpp"

namespace musa::assets {

class ZipArchive final : public Volume {
public:
    static Result<std::shared_ptr<const ZipArchive>> load(const std::filesystem::path& path);

    bool contains(const std::string& name) const override;
    std::vector<std::string> names() const override;
    Result<std::vector<std::uint8_t>> read(const std::string& name) const override;
    Result<std::unique_ptr<Stream>> open(const std::string& name) const override;

private:
    struct Entry {
        std::uint32_t local;
        std::uint32_t packed;
        std::uint32_t size;
        std::uint32_t crc;
        std::uint32_t method;
    };

    ZipArchive() = default;
    Result<std::unique_ptr<Stream>> source() const;

    std::filesystem::path path_;
    std::shared_ptr<const std::vector<std::uint8_t>> memory_;
    std::map<std::string, Entry> entries_;
    std::string label_;
};

}
