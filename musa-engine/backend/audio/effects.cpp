#include "musa-engine/backend/audio/effects.hpp"

#include <algorithm>

#include "musa-engine/backend/audio/synth.hpp"
#include "musa-engine/common/math/trig.hpp"

namespace musa::audio {

std::vector<std::int16_t> synthesize(const Effect& effect) {
    const auto samples = [](float seconds) { return static_cast<std::size_t>(std::clamp(seconds, 0.0f, 4.0f) * kSampleRate); };
    const std::size_t attack = samples(effect.attack), hold = samples(effect.hold), release = samples(effect.release);
    const std::size_t total = attack + hold + release;
    std::vector<std::int16_t> out(total * 2);
    float phase = 0.0f;
    std::uint32_t noise = 0x7FFFu;
    float level = 1.0f;
    float low[2]{}, high[2]{};
    const auto pass = [](float (&state)[2], float input, float cutoff) {
        const float w = std::clamp(cutoff, 1.0f, 20000.0f) * 6.2831853f / static_cast<float>(kSampleRate);
        const float a = w / (1.0f + w);
        state[0] += a * (input - state[0]);
        state[1] += a * (state[0] - state[1]);
        return state[1];
    };
    for (std::size_t i = 0; i < total; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(total);
        const float frequency = std::clamp(effect.from + (effect.to - effect.from) * t, 0.0f, 20000.0f);
        phase += frequency / static_cast<float>(kSampleRate);
        if (phase >= 1.0f) {
            phase -= static_cast<float>(static_cast<int>(phase));
            noise = (noise >> 1) | (((noise ^ (noise >> 1)) & 1u) << 14);
            level = (noise & 1u) ? 1.0f : -1.0f;
        }
        float value = 0.0f;
        switch (effect.wave) {
            case Wave::Square: value = phase < std::clamp(effect.duty, 0.05f, 0.95f) ? 1.0f : -1.0f; break;
            case Wave::Sine: value = static_cast<float>(math::sin(phase * 6.283185307179586)); break;
            case Wave::Saw: value = phase * 2.0f - 1.0f; break;
            case Wave::Triangle: value = phase < 0.5f ? phase * 4.0f - 1.0f : 3.0f - phase * 4.0f; break;
            case Wave::Noise: value = level; break;
        }
        if (effect.lowpass > 0.0f) value = pass(low, value, effect.lowpass + (effect.lowpass_to - effect.lowpass) * t);
        if (effect.highpass > 0.0f) value -= pass(high, value, effect.highpass + (effect.highpass_to - effect.highpass) * t);
        float envelope = 1.0f;
        if (i < attack) envelope = static_cast<float>(i) / static_cast<float>(attack);
        else if (i >= attack + hold) envelope = static_cast<float>(total - i) / static_cast<float>(release);
        const auto sample = static_cast<std::int16_t>(value * envelope * std::clamp(effect.volume, 0.0f, 1.0f) * 32767.0f);
        out[i * 2] = out[i * 2 + 1] = sample;
    }
    return out;
}

}
