#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "musa-engine/common/result/result.hpp"

namespace musa::audio {

inline constexpr int kSampleRate = 44100;

using Bytes = std::shared_ptr<const std::vector<std::uint8_t>>;

class Synth {
public:
    static Result<std::unique_ptr<Synth>> create(bool use_fm, Bytes soundfont);
    ~Synth();
    Synth(const Synth&) = delete;
    Synth& operator=(const Synth&) = delete;

    void send(std::span<const std::uint8_t> message);
    Result<void> play(Bytes song, bool loop);
    void stop();
    void loop(bool value);
    bool done() const;
    void mix(std::int32_t* stereo, std::size_t frames, float gain);

private:
    struct State;

    explicit Synth(std::unique_ptr<State> state);
    std::unique_ptr<State> state_;
};

}
