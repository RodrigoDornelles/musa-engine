/* @patch src/timer.cpp 45-45 */
#ifdef __EMSCRIPTEN__

#include <chrono>

static inline void getClockCount(unsigned long cc[2])
{
    const auto now = std::chrono::high_resolution_clock::now();
    const auto nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
    cc[0] = static_cast<unsigned long>(nanos & 0xFFFFFFFF);
    cc[1] = static_cast<unsigned long>((nanos >> 32) & 0xFFFFFFFF);
}

static inline void serialize()
{
}

static inline double loadClockCount(unsigned long cc[2])
{
    return static_cast<double>(cc[1]) * 4294967296.0 + static_cast<double>(cc[0]);
}

double dTimerResolution()
{
    return 1e-9;
}

double dTimerTicksPerSecond()
{
    return 1e9;
}

#elif defined(_WIN32)
/* @endpatch */
