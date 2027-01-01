#include "musa-engine/frontend/dev/script/snapshot.hpp"

namespace musa::script {

void Writer::mix(std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        signature_ ^= (value >> (i * 8)) & 0xffu;
        signature_ *= 0x100000001b3ULL;
    }
}

void Writer::raw(const void* data, std::size_t size) {
    const auto* p = static_cast<const std::uint8_t*>(data);
    bytes_.insert(bytes_.end(), p, p + size);
}

void Writer::tag(Tag tag, std::uint32_t extra) {
    bytes_.push_back(static_cast<std::uint8_t>(tag));
    mix(static_cast<std::uint32_t>(tag));
    if (tag == Tag::List || tag == Tag::Vec) {
        u32(extra);
        mix(extra);
    }
}

void Writer::text(std::string_view value) {
    tag(Tag::String);
    u32(static_cast<std::uint32_t>(value.size()));
    raw(value.data(), value.size());
}

Result<void> Reader::raw(void* out, std::size_t size) {
    if (pos_ + size > bytes_.size()) return failure("snapshot is truncated");
    std::memcpy(out, bytes_.data() + pos_, size);
    pos_ += size;
    return {};
}

Result<Tag> Reader::tag() {
    std::uint8_t value = 0;
    if (auto ok = raw(&value, 1); !ok) return std::unexpected{ok.error()};
    if (value > static_cast<std::uint8_t>(Tag::Vec)) return failure("snapshot has an unknown tag");
    return static_cast<Tag>(value);
}

Result<std::uint32_t> Reader::u32() {
    std::uint32_t value = 0;
    if (auto ok = raw(&value, sizeof value); !ok) return std::unexpected{ok.error()};
    return value;
}

Result<double> Reader::number() {
    double value = 0;
    if (auto ok = raw(&value, sizeof value); !ok) return std::unexpected{ok.error()};
    return value;
}

Result<std::string_view> Reader::text() {
    auto size = u32();
    if (!size) return std::unexpected{size.error()};
    if (pos_ + *size > bytes_.size()) return failure("snapshot is truncated");
    const std::string_view value{reinterpret_cast<const char*>(bytes_.data() + pos_), *size};
    pos_ += *size;
    return value;
}

Result<std::span<const std::uint8_t>> Reader::take(std::size_t size) {
    if (size > bytes_.size() - pos_) return failure("snapshot is truncated");
    const auto part = bytes_.subspan(pos_, size);
    pos_ += size;
    return part;
}

Result<void> Reader::floats(float* out, unsigned count) { return raw(out, count * sizeof(float)); }

}
