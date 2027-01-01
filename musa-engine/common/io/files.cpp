#include "musa-engine/common/io/files.hpp"

#include <algorithm>
#include <cstdio>
#include <mutex>

namespace musa {

namespace {

struct FileCloser {
    void operator()(std::FILE* file) const { std::fclose(file); }
};

using FileHandle = std::unique_ptr<std::FILE, FileCloser>;

class DiskStream final : public Stream {
public:
    DiskStream(FileHandle file, std::uint64_t size, std::string name) : file_{std::move(file)}, size_{size}, name_{std::move(name)} {}

    std::uint64_t size() const override { return size_; }
    std::uint64_t tell() const override { return at_; }
    bool direct() const override { return true; }

    Result<std::size_t> read(std::span<std::uint8_t> out) override {
        const auto wanted = static_cast<std::size_t>(std::min<std::uint64_t>(out.size(), size_ - at_));
        if (wanted == 0) return std::size_t{0};
        if (std::fread(out.data(), 1, wanted, file_.get()) != wanted) return failure("cannot read " + name_);
        at_ += wanted;
        return wanted;
    }

    Result<void> seek(std::uint64_t offset) override {
        if (offset > size_ || std::fseek(file_.get(), static_cast<long>(offset), SEEK_SET) != 0) return failure("cannot seek " + name_);
        at_ = offset;
        return {};
    }

private:
    FileHandle file_;
    std::uint64_t size_;
    std::uint64_t at_ = 0;
    std::string name_;
};

struct Mount {
    std::string prefix;
    std::shared_ptr<const Volume> volume;
};

struct Mounted {
    std::shared_ptr<const Volume> volume;
    std::string name;
};

std::mutex mounts_mutex;
std::vector<Mount> mounts;

std::string normalized(const std::filesystem::path& path) {
    std::string text = path.lexically_normal().generic_string();
    while (text.size() > 1 && text.ends_with('/')) text.pop_back();
    return text;
}

Mounted find_mount(const std::filesystem::path& path) {
    const std::lock_guard lock{mounts_mutex};
    if (mounts.empty()) return {};
    const std::string target = normalized(path);
    const Mount* best = nullptr;
    for (const Mount& mount : mounts) {
        const bool inside = target.starts_with(mount.prefix) && (target.size() == mount.prefix.size() || target[mount.prefix.size()] == '/');
        if (inside && (!best || mount.prefix.size() >= best->prefix.size())) best = &mount;
    }
    if (!best) return {};
    return {best->volume, target.size() == best->prefix.size() ? std::string{} : target.substr(best->prefix.size() + 1)};
}

}

void mount(const std::filesystem::path& prefix, std::shared_ptr<const Volume> volume) {
    const std::lock_guard lock{mounts_mutex};
    mounts.push_back({normalized(prefix), std::move(volume)});
}

void unmount(const Volume* volume) {
    const std::lock_guard lock{mounts_mutex};
    std::erase_if(mounts, [volume](const Mount& mount) { return mount.volume.get() == volume; });
}

std::optional<std::vector<std::string>> mounted_files(const std::filesystem::path& directory) {
    const Mounted found = find_mount(directory);
    if (!found.volume) return std::nullopt;
    const std::string base = found.name.empty() ? std::string{} : found.name + "/";
    std::vector<std::string> files;
    for (const std::string& name : found.volume->names()) {
        if (name.starts_with(base)) files.push_back(name.substr(base.size()));
    }
    return files;
}

bool file_exists(const std::filesystem::path& path) {
    if (const Mounted found = find_mount(path); found.volume) return found.volume->contains(found.name);
    std::error_code error;
    return std::filesystem::is_regular_file(path, error);
}

bool directory_exists(const std::filesystem::path& path) {
    if (const Mounted found = find_mount(path); found.volume) {
        if (found.name.empty()) return true;
        const std::string base = found.name + "/";
        return std::ranges::any_of(found.volume->names(), [&base](const std::string& name) { return name.starts_with(base); });
    }
    std::error_code error;
    return std::filesystem::is_directory(path, error);
}

Result<std::unique_ptr<Stream>> open_file(const std::filesystem::path& path) {
    if (const Mounted found = find_mount(path); found.volume) return found.volume->open(found.name);
    FileHandle file{std::fopen(path.c_str(), "rb")};
    if (!file) return failure("cannot open " + path.string());
    std::setvbuf(file.get(), nullptr, _IONBF, 0);
    std::fseek(file.get(), 0, SEEK_END);
    const long size = std::ftell(file.get());
    std::fseek(file.get(), 0, SEEK_SET);
    if (size < 0) return failure("cannot size " + path.string());
    return std::make_unique<DiskStream>(std::move(file), static_cast<std::uint64_t>(size), path.string());
}

Result<std::vector<std::uint8_t>> read_file(const std::filesystem::path& path) {
    if (const Mounted found = find_mount(path); found.volume) return found.volume->read(found.name);
    auto stream = open_file(path);
    if (!stream) return std::unexpected{stream.error()};
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>((*stream)->size()));
    if (auto read = (*stream)->read(bytes); !read) return std::unexpected{read.error()};
    return bytes;
}

Result<std::string> read_text(const std::filesystem::path& path) {
    auto bytes = read_file(path);
    if (!bytes) return std::unexpected{bytes.error()};
    return std::string{bytes->begin(), bytes->end()};
}

}
