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

}

extern "C" {
double musa_sin(double x) { return musa::math::sin(x); }
double musa_cos(double x) { return musa::math::cos(x); }
}
