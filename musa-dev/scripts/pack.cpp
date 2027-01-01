#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <zlib.h>

namespace fs = std::filesystem;

namespace {

constexpr std::uint64_t kSector = 2048;
constexpr std::uint32_t kPaddingId = 0xD935;
constexpr std::size_t kRatioFloor = 1u << 20;
constexpr std::size_t kMaxRatio = 200;
constexpr std::uint64_t kLimit32 = 0xffffffffu;
constexpr std::size_t kLimit16 = 0xffff;
constexpr std::uint32_t kVersion = 20;
constexpr std::uint32_t kMadeByUnix = (3u << 8) | kVersion;
constexpr std::uint32_t kUtf8Flag = 0x800;
constexpr std::uint32_t kStored = 0;
constexpr std::uint32_t kDeflate = 8;
constexpr std::uint32_t kDosDate = (1u << 5) | 1u;
constexpr std::uint32_t kAttributes = 0600u << 16;

struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct Entry {
    std::string name;
    std::uint32_t flags;
    std::uint32_t method;
    std::uint32_t crc;
    std::uint32_t packed;
    std::uint32_t size;
    std::uint32_t offset;
};

void put(std::string& out, std::uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; i++)
        out += static_cast<char>((value >> (8 * i)) & 0xff);
}

std::string read_file(const fs::path& path)
{
    std::ifstream in{path, std::ios::binary};
    if (!in)
        throw Error{std::format("{}: error: cannot open file", path.string())};
    return {std::istreambuf_iterator<char>{in}, {}};
}

std::string deflated(const std::string& data)
{
    z_stream stream{};
    if (deflateInit2(&stream, 9, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        throw Error{"error: cannot start deflate"};
    std::string out(deflateBound(&stream, static_cast<unsigned long>(data.size())), '\0');
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
    stream.avail_in = static_cast<std::uint32_t>(data.size());
    stream.next_out = reinterpret_cast<Bytef*>(out.data());
    stream.avail_out = static_cast<std::uint32_t>(out.size());
    const int status = deflate(&stream, Z_FINISH);
    out.resize(stream.total_out);
    deflateEnd(&stream);
    if (status != Z_STREAM_END)
        throw Error{"error: cannot deflate"};
    return out;
}

bool worth_it(std::size_t size, std::size_t packed)
{
    return packed < size && (size <= kRatioFloor || size / std::max<std::size_t>(packed, 1) <= kMaxRatio);
}

std::string padding(std::uint64_t offset, std::size_t name_size)
{
    std::uint64_t gap = (kSector - (offset + 30 + name_size) % kSector) % kSector;
    if (gap == 0)
        return {};
    if (gap < 4)
        gap += kSector;
    std::string extra;
    put(extra, kPaddingId, 2);
    put(extra, static_cast<std::uint32_t>(gap - 4), 2);
    extra.append(gap - 4, '\0');
    return extra;
}

bool hidden(const fs::path& relative)
{
    return std::ranges::any_of(relative, [](const fs::path& part) { return part.string().starts_with('.'); });
}

std::vector<fs::path> collect(const fs::path& source, const fs::path& target)
{
    const fs::path output = fs::weakly_canonical(target);
    std::vector<fs::path> files;
    for (const auto& item : fs::recursive_directory_iterator{source}) {
        const fs::path relative = item.path().lexically_relative(source);
        if (item.is_regular_file() && !hidden(relative) && fs::weakly_canonical(item.path()) != output)
            files.push_back(relative);
    }
    std::ranges::sort(files);
    return files;
}

void common_fields(std::string& out, const Entry& entry)
{
    put(out, kVersion, 2);
    put(out, entry.flags, 2);
    put(out, entry.method, 2);
    put(out, 0, 2);
    put(out, kDosDate, 2);
    put(out, entry.crc, 4);
    put(out, entry.packed, 4);
    put(out, entry.size, 4);
    put(out, static_cast<std::uint32_t>(entry.name.size()), 2);
}

void pack(const fs::path& source, const fs::path& target, bool compress, bool align)
{
    const std::vector<fs::path> files = collect(source, target);
    if (files.size() >= kLimit16)
        throw Error{"error: too many files, zip64 is not supported"};
    std::ofstream out{target, std::ios::binary};
    if (!out)
        throw Error{std::format("{}: error: cannot write file", target.string())};

    std::vector<Entry> entries;
    std::uint64_t offset = 0;
    for (const fs::path& relative : files) {
        const std::string name = relative.generic_string();
        std::string data = read_file(source / relative);
        if (data.size() >= kLimit32 || offset >= kLimit32 || name.size() > kLimit16)
            throw Error{std::format("{}: error: too large, zip64 is not supported", name)};
        const bool wide = std::ranges::any_of(name, [](char c) { return static_cast<unsigned char>(c) >= 0x80; });
        Entry entry{name, wide ? kUtf8Flag : 0, kStored,
            static_cast<std::uint32_t>(crc32(0, reinterpret_cast<const Bytef*>(data.data()), static_cast<std::uint32_t>(data.size()))),
            0, static_cast<std::uint32_t>(data.size()), static_cast<std::uint32_t>(offset)};
        if (compress) {
            std::string packed = deflated(data);
            if (worth_it(data.size(), packed.size())) {
                entry.method = kDeflate;
                data = std::move(packed);
            }
        }
        entry.packed = static_cast<std::uint32_t>(data.size());
        const std::string extra = align && entry.method == kStored ? padding(offset, name.size()) : std::string{};
        std::string header;
        put(header, 0x04034b50u, 4);
        common_fields(header, entry);
        put(header, static_cast<std::uint32_t>(extra.size()), 2);
        header += name;
        header += extra;
        out << header << data;
        offset += header.size() + data.size();
        entries.push_back(std::move(entry));
    }

    std::string directory;
    for (const Entry& entry : entries) {
        put(directory, 0x02014b50u, 4);
        put(directory, kMadeByUnix, 2);
        common_fields(directory, entry);
        put(directory, 0, 2);
        put(directory, 0, 2);
        put(directory, 0, 2);
        put(directory, 0, 2);
        put(directory, kAttributes, 4);
        put(directory, entry.offset, 4);
        directory += entry.name;
    }
    if (offset + directory.size() >= kLimit32)
        throw Error{"error: archive too large, zip64 is not supported"};
    const auto directory_size = static_cast<std::uint32_t>(directory.size());
    put(directory, 0x06054b50u, 4);
    put(directory, 0, 2);
    put(directory, 0, 2);
    put(directory, static_cast<std::uint32_t>(entries.size()), 2);
    put(directory, static_cast<std::uint32_t>(entries.size()), 2);
    put(directory, directory_size, 4);
    put(directory, static_cast<std::uint32_t>(offset), 4);
    put(directory, 0, 2);
    out << directory;
    out.close();
    if (!out)
        throw Error{std::format("{}: error: cannot write file", target.string())};
}

}

int main(int argc, char** argv)
{
    try {
        std::vector<fs::path> paths;
        bool compress = false;
        bool align = false;
        for (int i = 1; i < argc; i++) {
            const std::string_view arg{argv[i]};
            if (arg == "--deflate")
                compress = true;
            else if (arg == "--align")
                align = true;
            else if (arg.starts_with('-'))
                throw Error{std::format("error: unknown option {}", arg)};
            else
                paths.emplace_back(arg);
        }
        if (paths.size() != 2)
            throw Error{"usage: musa-pack <folder> <game.zip> [--deflate] [--align]"};
        if (!fs::is_directory(paths[0]))
            throw Error{std::format("{}: error: is not a folder", paths[0].string())};
        pack(paths[0], paths[1], compress, align);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
