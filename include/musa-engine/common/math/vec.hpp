#pragma once

#include "musa-engine/common/math/simd.hpp"

namespace musa::math {

template <int N>
struct Vec {
    static_assert(N >= 2 && N <= 4);

    f32x4 lanes{};

    constexpr Vec() = default;
    constexpr explicit Vec(f32x4 value) : lanes(value) {}
    constexpr Vec(float x, float y) requires(N == 2) : lanes{x, y, 0.0f, 0.0f} {}
    constexpr Vec(float x, float y, float z) requires(N == 3) : lanes{x, y, z, 0.0f} {}
    constexpr Vec(float x, float y, float z, float w) requires(N == 4) : lanes{x, y, z, w} {}

    static constexpr Vec splat_of(float value) {
        Vec out;
        for (int i = 0; i < N; ++i) out.lanes[i] = value;
        return out;
    }

    constexpr float x() const { return lanes[0]; }
    constexpr float y() const { return lanes[1]; }
    constexpr float z() const requires(N >= 3) { return lanes[2]; }
    constexpr float w() const requires(N == 4) { return lanes[3]; }
    constexpr float operator[](int i) const { return lanes[i]; }
    constexpr float& at(int i) { return reinterpret_cast<float(&)[4]>(lanes)[i]; }

    friend Vec operator+(Vec a, Vec b) { return Vec{a.lanes + b.lanes}; }
    friend Vec operator-(Vec a, Vec b) { return Vec{a.lanes - b.lanes}; }
    friend Vec operator*(Vec a, Vec b) { return Vec{a.lanes * b.lanes}; }
    friend Vec operator*(Vec a, float s) { return Vec{a.lanes * splat(s)}; }
    friend Vec operator*(float s, Vec a) { return a * s; }
    friend Vec operator/(Vec a, float s) { return a * (1.0f / s); }
    friend Vec operator-(Vec a) { return Vec{splat(0.0f) - a.lanes}; }
    friend bool operator==(Vec a, Vec b) {
        for (int i = 0; i < N; ++i) {
            if (a.lanes[i] != b.lanes[i]) return false;
        }
        return true;
    }
};

using Vec2 = Vec<2>;
using Vec3 = Vec<3>;
using Vec4 = Vec<4>;

template <int N>
inline float dot(Vec<N> a, Vec<N> b) { return horizontal_sum((a * b).lanes); }

template <int N>
inline float length_squared(Vec<N> v) { return dot(v, v); }

template <int N>
inline float length(Vec<N> v) { return __builtin_sqrtf(length_squared(v)); }

template <int N>
inline Vec<N> normalized(Vec<N> v) {
    const float len = length(v);
    return len > 0.0f ? v * (1.0f / len) : Vec<N>{};
}

template <int N>
inline Vec<N> lerp(Vec<N> a, Vec<N> b, float t) { return a + (b - a) * t; }

template <int N>
inline Vec<N> minimum(Vec<N> a, Vec<N> b) { return Vec<N>{minimum(a.lanes, b.lanes)}; }

template <int N>
inline Vec<N> maximum(Vec<N> a, Vec<N> b) { return Vec<N>{maximum(a.lanes, b.lanes)}; }

inline Vec3 cross(Vec3 a, Vec3 b) {
    return Vec3{shuffle<1, 2, 0, 3>(a.lanes) * shuffle<2, 0, 1, 3>(b.lanes) - shuffle<2, 0, 1, 3>(a.lanes) * shuffle<1, 2, 0, 3>(b.lanes)};
}

constexpr float clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
constexpr float lerp(float a, float b, float t) { return a + (b - a) * t; }

}
