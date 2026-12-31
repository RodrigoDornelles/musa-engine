#include "musa-engine/backend/audio/effects.hpp"

#include <algorithm>

#include "musa-engine/backend/audio/synth.hpp"
#include "musa-engine/common/math/trig.hpp"

namespace musa::audio {

namespace {

class Pcg64 {
public:
    constexpr Pcg64(std::uint64_t high, std::uint64_t low, std::uint64_t step_high, std::uint64_t step_low) : high_{high}, low_{low}, step_high_{step_high}, step_low_{step_low} {}

    double bipolar() {
        constexpr std::uint64_t kHigh = 0x2360ed051fc65da4ull, kLow = 0x4385df649fccf645ull;
        const std::uint64_t a0 = low_ & 0xFFFFFFFFu, a1 = low_ >> 32, b0 = kLow & 0xFFFFFFFFu, b1 = kLow >> 32;
        const std::uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0;
        const std::uint64_t middle = (p00 >> 32) + (p01 & 0xFFFFFFFFu) + (p10 & 0xFFFFFFFFu);
        std::uint64_t high = a1 * b1 + (p01 >> 32) + (p10 >> 32) + (middle >> 32) + low_ * kHigh + high_ * kLow;
        const std::uint64_t low = low_ * kLow + step_low_;
        high += step_high_ + (low < step_low_ ? 1u : 0u);
        high_ = high;
        low_ = low;
        const std::uint64_t mixed = high ^ low;
        const unsigned turn = static_cast<unsigned>(high >> 58);
        const std::uint64_t word = (mixed >> turn) | (mixed << ((64u - turn) & 63u));
        return static_cast<double>(word >> 11) * (2.0 / 9007199254740992.0) - 1.0;
    }

private:
    std::uint64_t high_, low_, step_high_, step_low_;
};

double exponential(double x) {
    constexpr double kLn2 = 0.6931471805599453;
    const double turns = __builtin_floor(x / kLn2 + 0.5);
    const double rest = x - turns * kLn2;
    double term = 1.0, sum = 1.0;
    for (int i = 1; i < 14; ++i) {
        term *= rest / i;
        sum += term;
    }
    return __builtin_ldexp(sum, static_cast<int>(turns));
}

double hyperbolic_tangent(double x) {
    if (x > 20.0) return 1.0;
    if (x < -20.0) return -1.0;
    const double twice = exponential(2.0 * x);
    return (twice - 1.0) / (twice + 1.0);
}

std::vector<double> burst(Pcg64 noise, std::size_t length) {
    std::vector<double> out(length);
    for (std::size_t i = 0; i < length; ++i) {
        const double fall = length > 1 ? 1.0 - static_cast<double>(i) / static_cast<double>(length - 1) : 1.0;
        out[i] = noise.bipolar() * fall * fall;
    }
    return out;
}

}

std::vector<std::int16_t> synthesize(const Modal& modal) {
    constexpr double kTurn = 6.283185307179586;
    constexpr double kRate = kSampleRate;
    const double strike = std::clamp(static_cast<double>(modal.strike), 0.0005, 0.02);
    const std::vector<double> excitation = burst({0x9c5b484bfedb756cull, 0x2a6e7d6f320fbc7eull, 0x922af2da2645f895ull, 0xa19857b95740937bull}, static_cast<std::size_t>(kRate * strike));
    const auto length_of = [&](const Mode& mode) { return static_cast<std::size_t>(kRate * std::clamp(static_cast<double>(mode.decay), 0.001, 3.0) * 1.3) + excitation.size(); };
    std::size_t total = 0;
    for (const Mode& mode : modal.modes) total = std::max(total, length_of(mode));
    std::vector<double> mix(total, 0.0);
    for (const Mode& mode : modal.modes) {
        const double w = kTurn * std::clamp(static_cast<double>(mode.hz), 20.0, 19000.0) / kRate;
        const double r = exponential(-6.907755278982137 / (std::clamp(static_cast<double>(mode.decay), 0.001, 3.0) * kRate));
        const double b1 = 2.0 * r * math::cos(w), b2 = -r * r;
        const double gain = math::sin(w) * mode.volume / 100.0;
        double one = 0.0, two = 0.0;
        for (std::size_t i = 0, end = length_of(mode); i < end; ++i) {
            const double y = (i < excitation.size() ? excitation[i] : 0.0) + b1 * one + b2 * two;
            two = one;
            one = y;
            mix[i] += y * gain;
        }
    }
    if (modal.hardness > 0.0f) {
        std::vector<double> click = burst({0x39ae6532d3e50ac7ull, 0x46b9d9ca8eb75227ull, 0xef2c576ba9a1e625ull, 0xb3381d405252f9efull}, static_cast<std::size_t>(kRate * 0.0018));
        click.resize(click.size() + 60, 0.0);
        const double half = kTurn * 0.5 * 1800.0 / kRate;
        const double warped = math::sin(half) / math::cos(half);
        const double forward = 1.0 / (1.0 + warped), feedback = (warped - 1.0) / (warped + 1.0);
        double previous = 0.0, output = 0.0, energy = 0.0;
        for (double& v : click) {
            output = forward * (v - previous) - feedback * output;
            previous = v;
            v = output;
            energy += v * v;
        }
        const double scale = energy > 0.0 ? 1.5 * std::clamp(static_cast<double>(modal.hardness), 0.0, 1.0) / __builtin_sqrt(energy) : 0.0;
        mix.resize(std::max(mix.size(), click.size()), 0.0);
        for (std::size_t i = 0; i < click.size(); ++i) mix[i] += click[i] * scale;
    }
    const double volume = std::clamp(static_cast<double>(modal.volume), 0.0, 1.0);
    const std::size_t fade = std::min<std::size_t>(mix.size(), 220);
    std::vector<std::int16_t> out(mix.size() * 2);
    for (std::size_t i = 0; i < mix.size(); ++i) {
        double value = 0.93 * hyperbolic_tangent(mix[i]) * volume;
        const std::size_t left = mix.size() - i;
        if (left <= fade && fade > 1) value *= static_cast<double>(left - 1) / static_cast<double>(fade - 1);
        out[i * 2] = out[i * 2 + 1] = static_cast<std::int16_t>(value * 32767.0);
    }
    return out;
}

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
