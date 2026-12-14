#pragma once

#include <cstdint>

namespace musa::math {

class Random {
public:
    constexpr explicit Random(std::uint64_t seed = 0x853c49e6748fea9bULL) { reseed(seed); }

    constexpr void reseed(std::uint64_t seed) {
        state_ = 0;
        next();
        state_ += seed;
        next();
    }

    constexpr std::uint32_t next() {
        const std::uint64_t old = state_;
        state_ = old * 6364136223846793005ULL + 1442695040888963407ULL;
        const auto xorshifted = static_cast<std::uint32_t>(((old >> 18u) ^ old) >> 27u);
        const auto rotation = static_cast<std::uint32_t>(old >> 59u);
        return (xorshifted >> rotation) | (xorshifted << ((~rotation + 1u) & 31u));
    }

    constexpr float unit() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    constexpr float range(float lo, float hi) { return lo + (hi - lo) * unit(); }

    static constexpr std::uint64_t hash64(std::uint64_t a, std::uint64_t b) {
        std::uint64_t z = a * 0x9e3779b97f4a7c15ULL + b * 0xbf58476d1ce4e5b9ULL + 0x94d049bb133111ebULL;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }

    static constexpr float to_unit(std::uint64_t bits) { return static_cast<float>(bits >> 40) * (1.0f / 16777216.0f); }

    static constexpr float hash_unit(std::int64_t a, std::int64_t b) {
        return to_unit(hash64(static_cast<std::uint64_t>(a), static_cast<std::uint64_t>(b)));
    }

    constexpr std::uint64_t state() const { return state_; }
    constexpr void set_state(std::uint64_t state) { state_ = state; }

private:
    std::uint64_t state_ = 0;
};

}
