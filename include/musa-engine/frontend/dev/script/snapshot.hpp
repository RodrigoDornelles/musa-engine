#pragma once

#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>

#include "musa-engine/common/result/result.hpp"

namespace musa::script {

enum class Tag : std::uint8_t { Null, False, True, Number, String, List, Vec };

class Writer {
public:
    void tag(Tag tag, std::uint32_t extra = 0);
    void number(double value) { raw(&value, sizeof value); }
    void text(std::string_view value);
    void floats(const float* values, unsigned count) { raw(values, count * sizeof(float)); }
    void u32(std::uint32_t value) { raw(&value, sizeof value); }

    const std::vector<std::uint8_t>& bytes() const { return bytes_; }
    std::uint64_t signature() const { return signature_; }

private:
    void raw(const void* data, std::size_t size);
    void mix(std::uint32_t value);

    std::vector<std::uint8_t> bytes_;
    std::uint64_t signature_ = 0xcbf29ce484222325ULL;
};

class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> bytes) : bytes_{bytes} {}

    Result<Tag> tag();
    Result<std::uint32_t> u32();
    Result<double> number();
    Result<std::string_view> text();
    Result<void> floats(float* out, unsigned count);
    Result<std::span<const std::uint8_t>> take(std::size_t size);
    bool exhausted() const { return pos_ == bytes_.size(); }

private:
    Result<void> raw(void* out, std::size_t size);

    std::span<const std::uint8_t> bytes_;
    std::size_t pos_ = 0;
};

}
