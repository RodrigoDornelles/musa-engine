#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "musa-engine/backend/audio/midi_sink.hpp"
#include "musa-engine/common/result/result.hpp"

namespace musa::audio::dreamcast {

class Music final : public MidiSink {
public:
    Music() = default;
    ~Music() override;
    Music(const Music&) = delete;
    Music& operator=(const Music&) = delete;

    Result<void> load(const std::uint8_t* bank);
    void send(std::span<const std::uint8_t> message) override;
    void level(float gain) override { level_ = gain; }
    void update(float seconds);
    unsigned playing() const;

private:
    struct Region {
        std::uint16_t flags;
        std::uint8_t low;
        std::uint8_t high;
        std::int16_t tuning;
        std::uint16_t gain;
        std::uint32_t loop_start;
        std::uint32_t loop_end;
        std::uint16_t wave;
        std::uint16_t articulation;
    };

    struct Articulation {
        std::int16_t attack;
        std::int16_t decay;
        std::int16_t sustain;
        std::int16_t release;
        std::int32_t pan;
    };

    struct Channel {
        std::uint8_t program = 0;
        std::uint8_t volume = 100;
        std::uint8_t expression = 127;
        std::uint8_t pan = 64;
        std::uint8_t chorus = 0;
        std::uint8_t reverb = 0;
        bool pedal = false;
        int bend = 0;
    };

    enum class Stage : std::uint8_t { Off, Attack, Decay, Sustain, Release };

    struct Voice {
        int chip = -1;
        Stage stage = Stage::Off;
        std::uint8_t channel = 0;
        std::uint8_t note = 0;
        std::uint8_t velocity = 0;
        bool held = false;
        const Region* region = nullptr;
        float envelope = 0.0f;
        float remaining = 0.0f;
        std::uint32_t age = 0;
        int frequency = 0;
        int volume = 0;
        int pan = 0;
        float detune = 0.0f;
        int spread = 0;
        float share = 1.0f;
        bool echo = false;
    };

    struct Echo {
        float due;
        bool on;
        std::uint8_t channel;
        std::uint8_t note;
        std::uint8_t velocity;
    };

    void note_on(unsigned channel, unsigned note, unsigned velocity);
    void start(Voice& voice, const Region& region, unsigned channel, unsigned note, unsigned velocity, float detune, int spread, float share);
    void note_off(unsigned channel, unsigned note);
    void release(Voice& voice);
    void repeat(const Echo& echo);
    void stop(Voice& voice);
    const Region* find(unsigned channel, unsigned note) const;
    int frequency_of(const Voice& voice) const;
    int volume_of(const Voice& voice) const;
    int pan_of(const Voice& voice) const;

    std::array<Channel, 16> channels_{};
    std::vector<Voice> voices_;
    std::vector<Echo> echoes_;
    float now_ = 0.0f;
    std::vector<Region> regions_;
    std::vector<Articulation> articulations_;
    std::vector<unsigned long> samples_;
    std::vector<std::uint32_t> lengths_;
    std::array<std::uint16_t, 128> programs_{};
    std::uint32_t drums_ = 0;
    std::uint32_t clock_ = 0;
    float level_ = 1.0f;
};

}
