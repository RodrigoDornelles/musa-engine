#include "musa-engine/infrastructure/dreamcast/reverb.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include <dc/g2bus.h>
#include <dc/sound/sound.h>
#include <dc/spu.h>

namespace musa::audio::dreamcast {

namespace {

constexpr std::uintptr_t kChip = 0xa0700000;
constexpr std::uint32_t kChannelSize = 0x80;
constexpr std::uint32_t kChannelSend = 0x20;
constexpr std::uint32_t kOutputs = 0x2000;
constexpr std::uint32_t kRingSetup = 0x2804;
constexpr std::uint32_t kCoefficients = 0x3000;
constexpr std::uint32_t kAddresses = 0x3200;
constexpr std::uint32_t kProgram = 0x3400;
constexpr std::uint32_t kTemporaries = 0x4000;
constexpr std::uint32_t kLoaded = 0x4400;
constexpr unsigned kChannels = 64;
constexpr unsigned kOutputCount = 16;
constexpr unsigned kSteps = 128;
constexpr unsigned kAddressCount = 64;
constexpr unsigned kTemporaryWords = 256;
constexpr unsigned kLoadedWords = 64;

constexpr std::uint32_t kRingBytes = 32 * 1024;
constexpr std::uint32_t kRingAlignment = 2 * 1024;
constexpr std::uint32_t kRingLength16k = 1u << 13;
constexpr std::uint32_t kPackedSilence = 0x60006000;

constexpr std::uint32_t kPanLeft = 0x1f;
constexpr std::uint32_t kPanRight = 0x0f;
constexpr std::uint32_t kOutputLevel = 0x0fu << 8;

constexpr unsigned kCombs = 6;
constexpr unsigned kAllpasses = 4;
constexpr unsigned kLines = 1 + kCombs + kAllpasses;
constexpr std::array<std::uint16_t, kLines> kDelays{661, 1116, 1188, 1277, 1356, 1422, 1491, 556, 441, 579, 464};
constexpr unsigned kFirstComb = 1;
constexpr unsigned kFirstAllpass = kFirstComb + kCombs;

constexpr float kUnity = 4095.0f / 4096.0f;
constexpr float kInputGain = 0.25f;
constexpr float kFeedback = 0.83f;
constexpr float kDamping = 0.3f;
constexpr float kCombShare = 0.5f;
constexpr float kDiffusion = 0.5f;

constexpr unsigned kMixBus = 0x20;

void store(std::uint32_t at, std::uint32_t value, unsigned index) {
    if (index % 8 == 0) g2_fifo_wait();
    g2_write_32_raw(kChip + at, value);
}

template <std::size_t N>
void upload(std::uint32_t at, const std::array<std::uint32_t, N>& values) {
    const g2_ctx_t context = g2_lock();
    for (unsigned i = 0; i < N; ++i) store(at + i * 4, values[i], i);
    g2_unlock(context);
}

void clear(std::uint32_t at, unsigned count) {
    const g2_ctx_t context = g2_lock();
    for (unsigned i = 0; i < count; ++i) store(at + i * 4, 0, i);
    g2_unlock(context);
}

void silence() {
    clear(kOutputs, kOutputCount);
    clear(kProgram, kSteps * 4);
    const g2_ctx_t context = g2_lock();
    for (unsigned i = 0; i < kChannels; ++i) store(i * kChannelSize + kChannelSend, 0, i);
    g2_unlock(context);
}

class Program {
public:
    std::array<std::uint32_t, kSteps * 4> code{};
    std::array<std::uint32_t, kSteps> coefficients{};
    std::array<std::uint32_t, kAddressCount> addresses{};

    void multiply_input(unsigned step, unsigned source, float gain) {
        code[step * 4 + 1] |= 1u << 15 | source << 7;
        coefficient(step, gain);
    }

    void multiply_temporary(unsigned step, unsigned slot, float gain) {
        code[step * 4] |= slot << 9;
        coefficient(step, gain);
    }

    void start(unsigned step) { code[step * 4 + 2] |= 1u << 1; }
    void accumulate(unsigned step) { code[step * 4 + 2] |= 1u; }

    void hold(unsigned step) {
        coefficient(step, 0.0f);
        accumulate(step);
    }

    void keep(unsigned step, unsigned slot) { code[step * 4] |= 1u << 8 | slot << 1; }
    void load(unsigned step, unsigned line) { code[step * 4 + 1] |= 1u << 6 | line << 1; }

    void read(unsigned step, unsigned line) {
        code[step * 4 + 2] |= 1u << 13;
        code[step * 4 + 3] |= (line * 2 + 1) << 9;
    }

    void write(unsigned step, unsigned line) {
        code[step * 4 + 2] |= 1u << 14;
        code[step * 4 + 3] |= line * 2 << 9;
    }

    void output(unsigned step, unsigned channel) { code[step * 4 + 2] |= 1u << 12 | channel << 8; }

private:
    void coefficient(unsigned step, float gain) {
        code[step * 4 + 1] |= 1u << 13;
        const int fixed = std::clamp(static_cast<int>(std::lround(gain * 4096.0f)), -4096, 4095);
        coefficients[step] = static_cast<std::uint32_t>(fixed * 8) & 0xffffu;
    }
};

Program build() {
    Program program;
    std::uint32_t base = 0;
    for (unsigned line = 0; line < kLines; ++line) {
        program.addresses[line * 2] = base;
        program.addresses[line * 2 + 1] = base + kDelays[line];
        base += kDelays[line] + 1u;
        program.read(1 + line * 2, line);
        program.load(3 + line * 2, line);
    }

    unsigned step = 1 + kLines * 2;
    program.multiply_input(step - 1, kMixBus, kUnity);
    program.start(step - 1);
    program.write(step, 0);
    step += 2;

    for (unsigned comb = 0; comb < kCombs; ++comb, step += 4) {
        const unsigned line = kFirstComb + comb;
        program.multiply_input(step, line, 1.0f - kDamping);
        program.start(step);
        if (comb) program.write(step, line - 1);
        program.multiply_temporary(step + 1, comb * 2 + 1, kDamping);
        program.accumulate(step + 1);
        program.keep(step + 2, comb * 2);
        program.multiply_input(step + 2, 0, kInputGain);
        program.start(step + 2);
        program.multiply_temporary(step + 3, comb * 2, kFeedback);
        program.accumulate(step + 3);
    }
    program.write(step, kFirstComb + kCombs - 1);

    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned comb = 0; comb < kCombs; ++comb, ++step) {
            program.multiply_input(step, kFirstComb + comb, side && comb % 2 ? -kCombShare : kCombShare);
            if (comb) program.accumulate(step);
            else program.start(step);
        }
        if (step % 2) program.hold(step++);
        for (unsigned pass = 0; pass < kAllpasses / 2; ++pass, step += 4) {
            const unsigned line = kFirstAllpass + side * (kAllpasses / 2) + pass;
            const unsigned slot = 40 + line * 2;
            program.multiply_input(step, line, kDiffusion);
            program.accumulate(step);
            program.write(step + 1, line);
            program.keep(step + 1, slot);
            program.multiply_input(step + 1, line, kUnity);
            program.start(step + 1);
            program.multiply_temporary(step + 2, slot, -kDiffusion);
            program.accumulate(step + 2);
            program.hold(step + 3);
        }
        program.output(step, side);
    }
    return program;
}

}

Reverb::~Reverb() {
    if (!memory_) return;
    silence();
    snd_mem_free(memory_);
}

bool Reverb::open() {
    if (memory_) return true;
    memory_ = snd_mem_malloc(kRingBytes + kRingAlignment);
    if (!memory_) return false;
    const std::uint32_t ring = (memory_ + kRingAlignment - 1) & ~(kRingAlignment - 1);

    silence();
    spu_memset(ring, kPackedSilence, kRingBytes);
    clear(kTemporaries, kTemporaryWords);
    clear(kLoaded, kLoadedWords);

    const Program program = build();
    upload(kCoefficients, program.coefficients);
    upload(kAddresses, program.addresses);
    upload(kRingSetup, std::array<std::uint32_t, 1>{kRingLength16k | ring / kRingAlignment});
    upload(kProgram, program.code);
    upload(kOutputs, std::array<std::uint32_t, 2>{kOutputLevel | kPanLeft, kOutputLevel | kPanRight});
    return true;
}

void Reverb::send(int chip, unsigned depth) {
    if (!memory_ || chip < 0 || static_cast<unsigned>(chip) >= kChannels) return;
    std::uint32_t level = 0;
    if (depth) {
        const int quieter = static_cast<int>(std::lround(40.0f * std::log10(127.0f / static_cast<float>(depth)) / 3.0f));
        level = static_cast<std::uint32_t>(std::clamp(15 - quieter, 0, 15));
    }
    upload(static_cast<std::uint32_t>(chip) * kChannelSize + kChannelSend, std::array<std::uint32_t, 1>{level << 4});
}

}
