#include "musa-engine/backend/formats/archive/zip.hpp"

#include <climits>
#include <cstdio>
#include <memory>
#include <string>

#include "musa-engine/common/io/files.hpp"

#define STBI_NO_STDIO
#include "stb_image.h"

namespace musa::assets {

namespace {

constexpr std::uint32_t kEndSignature = 0x06054b50u;
constexpr std::uint32_t kCentralSignature = 0x02014b50u;
constexpr std::uint32_t kLocalSignature = 0x04034b50u;
constexpr std::size_t kEndSize = 22;
constexpr std::size_t kCentralSize = 46;
constexpr std::size_t kLocalSize = 30;
constexpr std::uint64_t kMaxTotal = 512u << 20;

std::uint32_t u16(const std::uint8_t* at) { return static_cast<std::uint32_t>(at[0] | (at[1] << 8)); }
std::uint32_t u32(const std::uint8_t* at) { return u16(at) | (u16(at + 2) << 16); }

struct FileCloser {
    void operator()(std::FILE* file) const { std::fclose(file); }
};

bool stays_inside(const std::filesystem::path& path) {
    if (path.empty() || path.has_root_path()) return false;
    for (const auto& part : path) {
        if (part == "..") return false;
    }
    return true;
}

}

Result<void> extract_zip(const std::filesystem::path& archive, const std::filesystem::path& destination) {
    auto read = read_file(archive);
    if (!read) return std::unexpected{read.error()};
    const std::vector<std::uint8_t>& zip = *read;
    const std::string label = archive.filename().string() + ": ";

    if (zip.size() < kEndSize) return failure(label + "not a zip file");
    std::size_t end = zip.size() - kEndSize;
    const std::size_t lowest = end > 0xffff ? end - 0xffff : 0;
    while (u32(&zip[end]) != kEndSignature) {
        if (end == lowest) return failure(label + "not a zip file");
        --end;
    }
    const std::uint32_t count = u16(&zip[end + 10]);
    std::size_t at = u32(&zip[end + 16]);
    if (count == 0xffff || at == 0xffffffffu) return failure(label + "zip64 is not supported");

    std::uint64_t total = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (at + kCentralSize > zip.size() || u32(&zip[at]) != kCentralSignature) return failure(label + "corrupted directory");
        const std::uint8_t* entry = &zip[at];
        const std::uint32_t flags = u16(entry + 8);
        const std::uint32_t method = u16(entry + 10);
        const std::size_t packed = u32(entry + 20);
        const std::size_t size = u32(entry + 24);
        const std::size_t name_size = u16(entry + 28);
        const std::size_t local = u32(entry + 42);
        if (at + kCentralSize + name_size > zip.size()) return failure(label + "corrupted directory");
        const std::string name{reinterpret_cast<const char*>(entry + kCentralSize), name_size};
        at += kCentralSize + name_size + u16(entry + 30) + u16(entry + 32);

        if (name.ends_with('/')) continue;
        const std::filesystem::path relative{name};
        if (!stays_inside(relative)) return failure(label + "unsafe entry " + name);
        if (flags & 1) return failure(label + "encrypted entries are not supported: " + name);
        if (method != 0 && method != 8) return failure(label + "unsupported compression in " + name);
        total += size;
        if (total > kMaxTotal) return failure(label + "unpacks to more than 512 MiB");

        if (local + kLocalSize > zip.size() || u32(&zip[local]) != kLocalSignature) return failure(label + "corrupted entry " + name);
        const std::size_t data = local + kLocalSize + u16(&zip[local + 26]) + u16(&zip[local + 28]);
        if (data > zip.size() || packed > zip.size() - data || packed > INT_MAX) return failure(label + "truncated entry " + name);

        std::vector<std::uint8_t> bytes(size);
        if (method == 0) {
            if (packed != size) return failure(label + "corrupted entry " + name);
            bytes.assign(zip.begin() + static_cast<std::ptrdiff_t>(data), zip.begin() + static_cast<std::ptrdiff_t>(data + size));
        } else if (size > 0) {
            const int written = stbi_zlib_decode_noheader_buffer(reinterpret_cast<char*>(bytes.data()), static_cast<int>(size),
                                                                reinterpret_cast<const char*>(&zip[data]), static_cast<int>(packed));
            if (written != static_cast<int>(size)) return failure(label + "cannot decompress " + name);
        }

        const std::filesystem::path target = destination / relative;
        std::error_code error;
        std::filesystem::create_directories(target.parent_path(), error);
        const std::unique_ptr<std::FILE, FileCloser> file{std::fopen(target.c_str(), "wb")};
        if (!file || std::fwrite(bytes.data(), 1, bytes.size(), file.get()) != bytes.size()) return failure(label + "cannot write " + target.string());
    }
    return {};
}

}
