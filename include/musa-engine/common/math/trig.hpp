#pragma once

namespace musa::math {

double sin(double x);
double cos(double x);

inline float sin(float x) { return static_cast<float>(sin(static_cast<double>(x))); }
inline float cos(float x) { return static_cast<float>(cos(static_cast<double>(x))); }

double atan(double x);
double atan2(double y, double x);
double asin(double x);
double acos(double x);

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTau = 2.0f * kPi;

}
