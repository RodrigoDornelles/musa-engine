#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>

#include "musa-engine/backend/audio/sound_sink.hpp"

namespace musa::audio::dreamcast {

class Sounds final : public SoundSink {
public:
    Sounds() = default;
    ~Sounds() override;
    Sounds(const Sounds&) = delete;
    Sounds& operator=(const Sounds&) = delete;

    bool store(std::uint32_t id, std::span<const std::int16_t> stereo, unsigned rate) override;
    void play(std::uint32_t id, const std::string& group, float volume, float pan, float pitch, bool loop, std::size_t limit) override;
    void adjust(std::uint32_t id, float volume, float pan, float pitch) override;
    void stop(std::uint32_t id) override;
    void pause(std::uint32_t id, bool paused) override;
    void loop(std::uint32_t id, bool value) override;
    void level(const std::string& group, float gain) override;
    void update(float seconds);

private:
    struct Sample {
        unsigned long handle = 0;
        std::uint32_t frames = 0;
        unsigned rate = 0;
    };

    struct Voice {
        int chip = -1;
        std::uint32_t id = 0;
        std::string group;
        float volume = 0.0f;
        float pan = 0.0f;
        float pitch = 1.0f;
        float remaining = 0.0f;
        std::uint32_t age = 0;
        bool loop = false;
        bool paused = false;
    };

    bool ready();
    void start(Voice& voice);
    void refresh(const Voice& voice);
    void halt(Voice& voice);
    int frequency_of(const Voice& voice) const;
    int volume_of(const Voice& voice) const;

    std::unordered_map<std::uint32_t, Sample> samples_;
    std::unordered_map<std::string, float> levels_;
    std::array<Voice, 16> voices_{};
    std::uint32_t clock_ = 0;
    bool ready_ = false;
};

}
