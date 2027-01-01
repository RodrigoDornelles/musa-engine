#include "musa-engine/backend/formats/archive/zip.hpp"

#include <algorithm>
#include <array>
#include <cstring>

#include <zlib.h>

namespace musa::assets {

namespace {

constexpr std::uint32_t kEndSignature = 0x06054b50u;
constexpr std::uint32_t kCentralSignature = 0x02014b50u;
constexpr std::uint32_t kLocalSignature = 0x04034b50u;
constexpr std::size_t kEndSize = 22;
constexpr std::size_t kCentralSize = 46;
constexpr std::size_t kLocalSize = 30;
constexpr std::uint32_t kStored = 0;
constexpr std::uint32_t kDeflate = 8;
constexpr std::uint64_t kMaxTotal = 512u << 20;
constexpr std::uint32_t kMaxDirectory = 16u << 20;
constexpr std::uint32_t kMaxRatio = 200;
constexpr std::uint32_t kRatioFloor = 1u << 20;
constexpr std::size_t kInput = 16 * 1024;

std::uint32_t u16(const std::uint8_t* at) { return static_cast<std::uint32_t>(at[0] | (at[1] << 8)); }
std::uint32_t u32(const std::uint8_t* at) { return u16(at) | (u16(at + 2) << 16); }

Result<void> read_exact(Stream& stream, std::uint64_t at, std::span<std::uint8_t> out) {
    if (auto ok = stream.seek(at); !ok) return ok;
    auto read = stream.read(out);
    if (!read) return std::unexpected{read.error()};
    if (*read != out.size()) return failure("unexpected end of file");
    return {};
}

class MemoryStream final : public Stream {
public:
    explicit MemoryStream(std::shared_ptr<const std::vector<std::uint8_t>> bytes) : bytes_{std::move(bytes)} {}

    std::uint64_t size() const override { return bytes_->size(); }
    std::uint64_t tell() const override { return at_; }
    bool direct() const override { return true; }

    Result<std::size_t> read(std::span<std::uint8_t> out) override {
        const std::size_t count = std::min(out.size(), bytes_->size() - at_);
        if (count) std::memcpy(out.data(), bytes_->data() + at_, count);
        at_ += count;
        return count;
    }

    Result<void> seek(std::uint64_t offset) override {
        if (offset > bytes_->size()) return failure("seek past the end");
        at_ = static_cast<std::size_t>(offset);
        return {};
    }

private:
    std::shared_ptr<const std::vector<std::uint8_t>> bytes_;
    std::size_t at_ = 0;
};

class SliceStream final : public Stream {
public:
    SliceStream(std::unique_ptr<Stream> source, std::uint64_t start, std::uint64_t size) : source_{std::move(source)}, start_{start}, size_{size} {}

    std::uint64_t size() const override { return size_; }
    std::uint64_t tell() const override { return at_; }
    bool direct() const override { return source_->direct(); }

    Result<std::size_t> read(std::span<std::uint8_t> out) override {
        const auto wanted = static_cast<std::size_t>(std::min<std::uint64_t>(out.size(), size_ - at_));
        auto read = source_->read(out.first(wanted));
        if (read) at_ += *read;
        return read;
    }

    Result<void> seek(std::uint64_t offset) override {
        if (offset > size_) return failure("seek past the end");
        if (auto ok = source_->seek(start_ + offset); !ok) return ok;
        at_ = offset;
        return {};
    }

private:
    std::unique_ptr<Stream> source_;
    std::uint64_t start_;
    std::uint64_t size_;
    std::uint64_t at_ = 0;
};

class InflateStream final : public Stream {
public:
    InflateStream(std::unique_ptr<Stream> packed, std::uint64_t size, std::string name) : packed_{std::move(packed)}, input_(kInput), size_{size}, name_{std::move(name)} {
        ready_ = inflateInit2(&state_, -MAX_WBITS) == Z_OK;
    }

    ~InflateStream() override {
        if (ready_) inflateEnd(&state_);
    }

    std::uint64_t size() const override { return size_; }
    std::uint64_t tell() const override { return at_; }
    bool direct() const override { return false; }

    Result<std::size_t> read(std::span<std::uint8_t> out) override {
        if (!ready_) return failure("cannot start inflate for " + name_);
        const auto wanted = static_cast<std::size_t>(std::min<std::uint64_t>(out.size(), size_ - at_));
        if (wanted == 0) return std::size_t{0};
        state_.next_out = out.data();
        state_.avail_out = static_cast<std::uint32_t>(wanted);
        while (state_.avail_out > 0) {
            if (state_.avail_in == 0) {
                auto read = packed_->read(input_);
                if (!read) return std::unexpected{read.error()};
                state_.next_in = input_.data();
                state_.avail_in = static_cast<std::uint32_t>(*read);
            }
            const auto status = inflate(&state_, Z_NO_FLUSH);
            if (status == Z_STREAM_END) break;
            if (status != Z_OK) return failure("cannot decompress " + name_);
        }
        if (state_.avail_out > 0) return failure("cannot decompress " + name_);
        at_ += wanted;
        return wanted;
    }

    Result<void> seek(std::uint64_t offset) override {
        if (offset > size_) return failure("seek past the end of " + name_);
        if (offset < at_) {
            if (auto ok = packed_->seek(0); !ok) return ok;
            if (!ready_ || inflateReset(&state_) != Z_OK) return failure("cannot rewind " + name_);
            state_.avail_in = 0;
            at_ = 0;
        }
        std::array<std::uint8_t, 1024> discard;
        while (at_ < offset) {
            const auto step = static_cast<std::size_t>(std::min<std::uint64_t>(discard.size(), offset - at_));
            if (auto read = this->read(std::span{discard}.first(step)); !read) return std::unexpected{read.error()};
        }
        return {};
    }

private:
    std::unique_ptr<Stream> packed_;
    std::vector<std::uint8_t> input_;
    z_stream state_{};
    std::uint64_t size_;
    std::uint64_t at_ = 0;
    std::string name_;
    bool ready_ = false;
};

bool stays_inside(const std::filesystem::path& path) {
    if (path.empty() || path.has_root_path()) return false;
    for (const auto& part : path) {
        if (part == "..") return false;
    }
    return true;
}

}

Result<std::unique_ptr<Stream>> ZipArchive::source() const {
    if (memory_) return std::make_unique<MemoryStream>(memory_);
    return open_file(path_);
}

Result<std::shared_ptr<const ZipArchive>> ZipArchive::load(const std::filesystem::path& path) {
    std::shared_ptr<ZipArchive> archive{new ZipArchive};
    archive->path_ = path;
    archive->label_ = path.filename().string() + ": ";
    const std::string& label = archive->label_;

    auto opened = open_file(path);
    if (!opened) return std::unexpected{opened.error()};
    std::unique_ptr<Stream> stream = std::move(*opened);
    if (!stream->direct()) {
        auto bytes = read_file(path);
        if (!bytes) return std::unexpected{bytes.error()};
        archive->memory_ = std::make_shared<const std::vector<std::uint8_t>>(std::move(*bytes));
        stream = std::make_unique<MemoryStream>(archive->memory_);
    }

    const std::uint64_t length = stream->size();
    if (length < kEndSize) return failure(label + "not a zip file");
    std::vector<std::uint8_t> tail(static_cast<std::size_t>(std::min<std::uint64_t>(length, kEndSize + 0xffff)));
    const std::uint64_t tail_at = length - tail.size();
    if (auto ok = read_exact(*stream, tail_at, tail); !ok) return std::unexpected{ok.error()};
    std::size_t end = tail.size() - kEndSize;
    while (u32(&tail[end]) != kEndSignature) {
        if (end == 0) return failure(label + "not a zip file");
        --end;
    }
    const std::uint32_t count = u16(&tail[end + 10]);
    const std::uint32_t directory_size = u32(&tail[end + 12]);
    const std::uint32_t directory_at = u32(&tail[end + 16]);
    if (count == 0xffff || directory_at == 0xffffffffu) return failure(label + "zip64 is not supported");
    if (directory_size > kMaxDirectory || std::uint64_t{directory_at} + directory_size > tail_at + end) return failure(label + "corrupted directory");

    std::vector<std::uint8_t> directory(directory_size);
    if (auto ok = read_exact(*stream, directory_at, directory); !ok) return std::unexpected{ok.error()};

    std::uint64_t total = 0;
    std::size_t at = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (at + kCentralSize > directory.size() || u32(&directory[at]) != kCentralSignature) return failure(label + "corrupted directory");
        const std::uint8_t* header = &directory[at];
        const std::uint32_t flags = u16(header + 8);
        const Entry entry{u32(header + 42), u32(header + 20), u32(header + 24), u32(header + 16), u16(header + 10)};
        const std::size_t name_size = u16(header + 28);
        if (at + kCentralSize + name_size > directory.size()) return failure(label + "corrupted directory");
        const std::string name{reinterpret_cast<const char*>(header + kCentralSize), name_size};
        at += kCentralSize + name_size + u16(header + 30) + u16(header + 32);

        if (name.ends_with('/')) continue;
        const std::filesystem::path relative{name};
        if (!stays_inside(relative)) return failure(label + "unsafe entry " + name);
        if (flags & 1) return failure(label + "encrypted entries are not supported: " + name);
        if (entry.method != kStored && entry.method != kDeflate) return failure(label + "unsupported compression in " + name);
        total += entry.size;
        if (total > kMaxTotal) return failure(label + "unpacks to more than 512 MiB");
        if (entry.method == kStored && entry.packed != entry.size) return failure(label + "corrupted entry " + name);
        if (entry.size > kRatioFloor && entry.size / std::max<std::uint32_t>(entry.packed, 1) > kMaxRatio) return failure(label + name + " expands too far");
        if (std::uint64_t{entry.local} + kLocalSize + entry.packed > directory_at) return failure(label + "truncated entry " + name);
        archive->entries_.insert_or_assign(relative.lexically_normal().generic_string(), entry);
    }
    return std::shared_ptr<const ZipArchive>{std::move(archive)};
}

bool ZipArchive::contains(const std::string& name) const { return entries_.contains(name); }

std::vector<std::string> ZipArchive::names() const {
    std::vector<std::string> names;
    names.reserve(entries_.size());
    for (const auto& [name, entry] : entries_) names.push_back(name);
    return names;
}

Result<std::unique_ptr<Stream>> ZipArchive::open(const std::string& name) const {
    const auto found = entries_.find(name);
    if (found == entries_.end()) return failure("cannot open " + label_ + name);
    const Entry& entry = found->second;
    auto stream = source();
    if (!stream) return std::unexpected{stream.error()};
    std::array<std::uint8_t, kLocalSize> header;
    if (auto ok = read_exact(**stream, entry.local, header); !ok) return std::unexpected{ok.error()};
    if (u32(header.data()) != kLocalSignature) return failure(label_ + "corrupted entry " + name);
    const std::uint64_t data = std::uint64_t{entry.local} + kLocalSize + u16(&header[26]) + u16(&header[28]);
    if (data + entry.packed > (*stream)->size()) return failure(label_ + "truncated entry " + name);
    auto packed = std::make_unique<SliceStream>(std::move(*stream), data, entry.packed);
    if (auto ok = packed->seek(0); !ok) return std::unexpected{ok.error()};
    if (entry.method == kStored) return packed;
    return std::make_unique<InflateStream>(std::move(packed), entry.size, label_ + name);
}

Result<std::vector<std::uint8_t>> ZipArchive::read(const std::string& name) const {
    auto stream = open(name);
    if (!stream) return std::unexpected{stream.error()};
    const Entry& entry = entries_.find(name)->second;
    std::vector<std::uint8_t> bytes(entry.size);
    auto read = (*stream)->read(bytes);
    if (!read) return std::unexpected{read.error()};
    if (*read != bytes.size() || crc32(0, bytes.data(), static_cast<std::uint32_t>(bytes.size())) != entry.crc) return failure(label_ + "corrupted entry " + name);
    return bytes;
}

}
