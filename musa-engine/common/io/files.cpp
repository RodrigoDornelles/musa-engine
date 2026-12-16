#include "musa-engine/common/io/files.hpp"

#include <cstdio>
#include <memory>

namespace musa {

namespace {

struct FileCloser {
    void operator()(std::FILE* file) const { std::fclose(file); }
};

}

Result<std::vector<std::uint8_t>> read_file(const std::filesystem::path& path) {
    const std::unique_ptr<std::FILE, FileCloser> file{std::fopen(path.c_str(), "rb")};
    if (!file) return failure("cannot open " + path.string());
    std::fseek(file.get(), 0, SEEK_END);
    const long size = std::ftell(file.get());
    std::fseek(file.get(), 0, SEEK_SET);
    if (size < 0) return failure("cannot size " + path.string());
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    if (std::fread(bytes.data(), 1, bytes.size(), file.get()) != bytes.size()) return failure("cannot read " + path.string());
    return bytes;
}

Result<std::string> read_text(const std::filesystem::path& path) {
    auto bytes = read_file(path);
    if (!bytes) return std::unexpected{bytes.error()};
    return std::string{bytes->begin(), bytes->end()};
}

}
