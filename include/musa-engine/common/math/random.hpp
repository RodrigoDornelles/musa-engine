#pragma once

#include <cstdint>
#include <cstring>

namespace musa::math {

template <class T>
void xoshiro128_advance(T (&s)[4]) {
    const T t = s[1] << 9;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = (s[3] << 11) | (s[3] >> 21);
}

class Random {
public:
    static constexpr unsigned kLanes = 4;

    struct State {
        std::uint32_t word[4][kLanes];
        std::uint32_t lane;
    };

    explicit Random(std::uint64_t seed = 0x853c49e6748fea9bULL) { reseed(seed); }

    void reseed(std::uint64_t seed) {
        for (unsigned lane = 0; lane < kLanes; ++lane) {
            for (unsigned w = 0; w < 4; ++w) state_.word[w][lane] = static_cast<std::uint32_t>(hash64(seed, lane * 4 + w) >> 32);
        }
        state_.lane = 0;
    }

    std::uint32_t next() {
        const std::uint32_t out = state_.word[0][state_.lane] + state_.word[3][state_.lane];
        if (++state_.lane == kLanes) advance();
        return out;
    }

    std::uint32_t below(std::uint32_t span) { return static_cast<std::uint32_t>((std::uint64_t{next()} * span) >> 32); }
    float unit() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }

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

    const State& state() const { return state_; }
    void set_state(const State& state) {
        state_ = state;
        state_.lane %= kLanes;
    }

private:
    using Lanes = std::uint32_t __attribute__((vector_size(16)));

    void advance() {
        Lanes s[4];
        std::memcpy(s, state_.word, sizeof s);
        xoshiro128_advance(s);
        std::memcpy(state_.word, s, sizeof s);
        state_.lane = 0;
    }

    State state_{};
};

}
