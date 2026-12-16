#pragma once

#include <cstdint>

namespace musa::math {

using f32x4 = float __attribute__((vector_size(16)));
using i32x4 = std::int32_t __attribute__((vector_size(16)));

constexpr f32x4 splat(float value) { return f32x4{value, value, value, value}; }

template <int A, int B, int C, int D>
inline f32x4 shuffle(f32x4 v) {
#if defined(__clang__)
    return __builtin_shufflevector(v, v, A, B, C, D);
#else
    return __builtin_shuffle(v, i32x4{A, B, C, D});
#endif
}

inline float horizontal_sum(f32x4 v) { return (v[0] + v[1]) + (v[2] + v[3]); }

inline f32x4 square_root(f32x4 v) {
    return f32x4{__builtin_sqrtf(v[0]), __builtin_sqrtf(v[1]), __builtin_sqrtf(v[2]), __builtin_sqrtf(v[3])};
}

inline f32x4 minimum(f32x4 a, f32x4 b) { return (a < b) ? a : b; }
inline f32x4 maximum(f32x4 a, f32x4 b) { return (a > b) ? a : b; }

}
