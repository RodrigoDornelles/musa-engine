#pragma once

#include <array>

#include "musa-engine/common/math/trig.hpp"
#include "musa-engine/common/math/vec.hpp"

namespace musa::math {

struct Mat4 {
    std::array<f32x4, 4> columns{f32x4{1, 0, 0, 0}, f32x4{0, 1, 0, 0}, f32x4{0, 0, 1, 0}, f32x4{0, 0, 0, 1}};

    static Mat4 identity() { return {}; }

    static Mat4 translation(Vec3 t) {
        Mat4 m;
        m.columns[3] = f32x4{t.x(), t.y(), t.z(), 1.0f};
        return m;
    }

    static Mat4 scaling(Vec3 s) {
        Mat4 m;
        m.columns[0][0] = s.x();
        m.columns[1][1] = s.y();
        m.columns[2][2] = s.z();
        return m;
    }

    static Mat4 rotation_x(float radians) {
        const float c = cos(radians);
        const float s = sin(radians);
        Mat4 m;
        m.columns[1] = f32x4{0, c, s, 0};
        m.columns[2] = f32x4{0, -s, c, 0};
        return m;
    }

    static Mat4 rotation_y(float radians) {
        const float c = cos(radians);
        const float s = sin(radians);
        Mat4 m;
        m.columns[0] = f32x4{c, 0, -s, 0};
        m.columns[2] = f32x4{s, 0, c, 0};
        return m;
    }

    static Mat4 rotation_z(float radians) {
        const float c = cos(radians);
        const float s = sin(radians);
        Mat4 m;
        m.columns[0] = f32x4{c, s, 0, 0};
        m.columns[1] = f32x4{-s, c, 0, 0};
        return m;
    }

    static Mat4 perspective(float fov_y, float aspect, float near_plane, float far_plane) {
        const float f = cos(fov_y * 0.5f) / sin(fov_y * 0.5f);
        const float range = near_plane - far_plane;
        Mat4 m;
        m.columns[0] = f32x4{f / aspect, 0, 0, 0};
        m.columns[1] = f32x4{0, f, 0, 0};
        m.columns[2] = f32x4{0, 0, (far_plane + near_plane) / range, -1};
        m.columns[3] = f32x4{0, 0, 2.0f * far_plane * near_plane / range, 0};
        return m;
    }

    static Mat4 look_at(Vec3 eye, Vec3 target, Vec3 up) {
        const Vec3 forward = normalized(target - eye);
        const Vec3 side = normalized(cross(forward, up));
        const Vec3 above = cross(side, forward);
        Mat4 m;
        m.columns[0] = f32x4{side.x(), above.x(), -forward.x(), 0};
        m.columns[1] = f32x4{side.y(), above.y(), -forward.y(), 0};
        m.columns[2] = f32x4{side.z(), above.z(), -forward.z(), 0};
        m.columns[3] = f32x4{-dot(side, eye), -dot(above, eye), dot(forward, eye), 1};
        return m;
    }

    friend Mat4 operator*(const Mat4& a, const Mat4& b) {
        Mat4 out;
        for (int j = 0; j < 4; ++j) {
            const f32x4 col = b.columns[j];
            out.columns[j] = ((a.columns[0] * splat(col[0]) + a.columns[1] * splat(col[1])) + a.columns[2] * splat(col[2])) +
                             a.columns[3] * splat(col[3]);
        }
        return out;
    }

    Vec3 transform_point(Vec3 p) const {
        const f32x4 r = (columns[0] * splat(p.x()) + columns[1] * splat(p.y())) + (columns[2] * splat(p.z()) + columns[3]);
        return Vec3{r[0], r[1], r[2]};
    }

    const float* data() const { return reinterpret_cast<const float*>(columns.data()); }
};

}
