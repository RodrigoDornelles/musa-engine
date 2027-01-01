#pragma once

#include <math.h>

#ifdef __cplusplus
#include <cmath>
extern "C" {
#endif

double musa_sin(double x);
double musa_cos(double x);
double musa_atan2(double y, double x);
double musa_asin(double x);
double musa_acos(double x);
float musa_sinf(float x);
float musa_cosf(float x);
float musa_atan2f(float y, float x);
float musa_asinf(float x);
float musa_acosf(float x);

#ifdef __cplusplus
}
#endif

#define sin musa_sin
#define cos musa_cos
#define atan2 musa_atan2
#define asin musa_asin
#define acos musa_acos
#define sinf musa_sinf
#define cosf musa_cosf
#define atan2f musa_atan2f
#define asinf musa_asinf
#define acosf musa_acosf
