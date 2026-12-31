#pragma once

#include <cstdint>
#include <vector>

#include "musa-engine/common/result/result.hpp"

namespace musa::audio {

enum class Wave : std::uint8_t { Square, Sine, Saw, Triangle, Noise };

struct Effect {
    Wave wave = Wave::Square;
    float from = 440.0f;
    float to = 440.0f;
    float attack = 0.005f;
    float hold = 0.1f;
    float release = 0.1f;
    float volume = 0.5f;
    float duty = 0.5f;
    float lowpass = 0.0f;
    float lowpass_to = 0.0f;
    float highpass = 0.0f;
    float highpass_to = 0.0f;
};

inline constexpr std::size_t kMaxModes = 64;

struct Mode {
    float hz = 440.0f;
    float decay = 0.05f;
    float volume = 20.0f;
};

struct Modal {
    std::vector<Mode> modes;
    float strike = 0.0022f;
    float hardness = 0.0f;
    float volume = 1.0f;
};

std::vector<std::int16_t> synthesize(const Effect& effect);
std::vector<std::int16_t> synthesize(const Modal& modal);

}
