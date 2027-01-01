#include "musa-engine/common/math/trig.hpp"

#include <cmath>

namespace {

constexpr double kInvPio2 = 6.36619772367581382433e-01;
constexpr double kPio2Head = 1.57079632673412561417e+00;
constexpr double kPio2Tail = 6.07710050650619224932e-11;
constexpr double kTwoPi = 6.28318530717958647693e+00;

constexpr double S1 = -1.66666666666666324348e-01, S2 = 8.33333333332248946124e-03, S3 = -1.98412698298579493134e-04;
constexpr double S4 = 2.75573137070700676789e-06, S5 = -2.50507602534068634195e-08, S6 = 1.58969099521155010221e-10;
constexpr double C1 = 4.16666666666666019037e-02, C2 = -1.38888888888741095749e-03, C3 = 2.48015872894767294178e-05;
constexpr double C4 = -2.75573143513906633035e-07, C5 = 2.08757232129817482790e-09, C6 = -1.13596475577881948265e-11;

double sin_kernel(double x) {
    const double z = x * x;
    const double w = z * z;
    const double r = S2 + z * (S3 + z * S4) + z * w * (S5 + z * S6);
    return x + z * x * (S1 + z * r);
}

double cos_kernel(double x) {
    const double z = x * x;
    const double w = z * z;
    const double r = z * (C1 + z * (C2 + z * C3)) + w * w * (C4 + z * (C5 + z * C6));
    const double half = 0.5 * z;
    const double a = 1.0 - half;
    return a + (((1.0 - a) - half) + z * r);
}

double reduce(double x, int& quadrant) {
    if (std::fabs(x) > 1e5) x = std::fmod(x, kTwoPi);
    const double n = std::nearbyint(x * kInvPio2);
    quadrant = static_cast<int>(n) & 3;
    return (x - n * kPio2Head) - n * kPio2Tail;
}

constexpr double kAtanHigh[4] = {4.63647609000806093515e-01, 7.85398163397448278999e-01, 9.82793723247329054082e-01, 1.57079632679489655800e+00};
constexpr double kAtanLow[4] = {2.26987774529616870924e-17, 3.06161699786838301793e-17, 1.39033110312309984516e-17, 6.12323399573676603587e-17};
constexpr double kAtan[11] = {3.33333333333329318027e-01, -1.99999999998764832476e-01, 1.42857142725034663711e-01, -1.11111104054623557880e-01,
                              9.09088713343650656196e-02, -7.69187620504482999495e-02, 6.66107313738753120669e-02, -5.83357013379057348645e-02,
                              4.97687799461593236017e-02, -3.65315727442169155270e-02, 1.62858201153657823623e-02};
constexpr double kPi64 = 3.14159265358979311600e+00;

}

namespace musa::math {

double sin(double x) {
    int q;
    const double r = reduce(x, q);
    return q == 0 ? sin_kernel(r) : q == 1 ? cos_kernel(r) : q == 2 ? -sin_kernel(r) : -cos_kernel(r);
}

double cos(double x) {
    int q;
    const double r = reduce(x, q);
    return q == 0 ? cos_kernel(r) : q == 1 ? -sin_kernel(r) : q == 2 ? -cos_kernel(r) : sin_kernel(r);
}

double atan(double x) {
    if (x != x) return x;
    const double a = std::fabs(x);
    int id = -1;
    double r = a;
    if (a >= 0.4375) {
        if (a < 0.6875) {
            id = 0;
            r = (2.0 * a - 1.0) / (2.0 + a);
        } else if (a < 1.1875) {
            id = 1;
            r = (a - 1.0) / (a + 1.0);
        } else if (a < 2.4375) {
            id = 2;
            r = (a - 1.5) / (1.0 + 1.5 * a);
        } else {
            id = 3;
            r = -1.0 / a;
        }
    }
    const double z = r * r;
    const double w = z * z;
    const double s1 = z * (kAtan[0] + w * (kAtan[2] + w * (kAtan[4] + w * (kAtan[6] + w * (kAtan[8] + w * kAtan[10])))));
    const double s2 = w * (kAtan[1] + w * (kAtan[3] + w * (kAtan[5] + w * (kAtan[7] + w * kAtan[9]))));
    const double out = id < 0 ? r - r * (s1 + s2) : kAtanHigh[id] - ((r * (s1 + s2) - kAtanLow[id]) - r);
    return std::signbit(x) ? -out : out;
}

double atan2(double y, double x) {
    if (x != x || y != y) return x + y;
    if (y == 0.0) return std::signbit(x) ? std::copysign(kPi64, y) : y;
    if (x == 0.0) return std::copysign(0.5 * kPi64, y);
    if (std::isinf(x) && std::isinf(y)) return std::copysign(x > 0 ? 0.25 * kPi64 : 0.75 * kPi64, y);
    const double base = atan(std::fabs(y / x));
    return std::copysign(x > 0 ? base : kPi64 - base, y);
}

double asin(double x) { return atan2(x, std::sqrt((1.0 - x) * (1.0 + x))); }

double acos(double x) { return atan2(std::sqrt((1.0 - x) * (1.0 + x)), x); }

}

extern "C" {
double musa_sin(double x) { return musa::math::sin(x); }
double musa_cos(double x) { return musa::math::cos(x); }
double musa_atan2(double y, double x) { return musa::math::atan2(y, x); }
double musa_asin(double x) { return musa::math::asin(x); }
double musa_acos(double x) { return musa::math::acos(x); }
float musa_sinf(float x) { return musa::math::sin(x); }
float musa_cosf(float x) { return musa::math::cos(x); }
float musa_atan2f(float y, float x) { return static_cast<float>(musa::math::atan2(static_cast<double>(y), static_cast<double>(x))); }
float musa_asinf(float x) { return static_cast<float>(musa::math::asin(static_cast<double>(x))); }
float musa_acosf(float x) { return static_cast<float>(musa::math::acos(static_cast<double>(x))); }
}
