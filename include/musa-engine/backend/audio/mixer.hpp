#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "musa-engine/backend/audio/effects.hpp"
#include "musa-engine/backend/audio/midi_sink.hpp"
#include "musa-engine/backend/audio/sound_sink.hpp"
#include "musa-engine/backend/audio/synth.hpp"
#include "musa-engine/backend/formats/audio/decoder.hpp"

namespace musa::audio {

using SoundId = std::uint32_t;

inline constexpr std::size_t kMaxVoices = 16;
inline constexpr std::size_t kMaxSounds = 512;
inline constexpr std::size_t kMaxSoundFrames = static_cast<std::size_t>(kSampleRate) * 60;

struct Play {
    std::string group = "sfx";
    float volume = 1.0f;
    float pan = 0.0f;
    float pitch = 1.0f;
    bool loop = false;
    std::size_t limit = kMaxVoices;
};

class Mixer {
public:
    Result<void> configure(bool use_fm, std::vector<std::uint8_t> soundfont);

    SoundId find(const std::string& key, bool stream) const;
    Result<SoundId> load(const std::string& key, std::vector<std::uint8_t> bytes, bool stream);
    Result<SoundId> add(std::vector<std::int16_t> stereo);
    bool valid(SoundId id) const { return id >= 1 && id <= clips_.size(); }

    void play(SoundId id, const Play& how);
    Result<void> music(SoundId id, float volume, bool loop);
    void adjust(SoundId id, float volume, float pan, float pitch);
    void stop(SoundId id);
    void pause(SoundId id, bool paused);
    void loop(SoundId id, bool value);
    bool music_playing() const { return music_ != 0; }

    void volume(const std::string& group, float value);
    Result<void> midi(std::span<const std::uint8_t> message);
    void route_midi(MidiSink* sink) { sink_ = sink; }
    void route_sounds(SoundSink* sounds) { sounds_ = sounds; }

    void set_audible(bool audible) { audible_ = audible; }
    void render(std::span<std::int16_t> stereo);

private:
    using Samples = std::shared_ptr<const std::vector<std::int16_t>>;

    struct Clip {
        Samples samples;
        Bytes file;
        bool midi = false;
        bool routed = false;
    };

    struct Voice {
        SoundId id = 0;
        std::string group;
        Samples samples;
        double at = 0.0;
        double step = 1.0;
        float left = 1.0f;
        float right = 1.0f;
        bool loop = false;
        bool paused = false;
        float target_left = 0.0f;
        float target_right = 0.0f;
        double target_step = 1.0;
        unsigned ramp = 0;
    };

    struct Stream {
        std::unique_ptr<assets::AudioDecoder> decoder;
        bool loop = false;
        std::int16_t previous[2]{};
        std::int16_t next[2]{};
        double phase = 1.0;
    };

    Result<Synth*> live();
    Result<SoundId> keep(const std::string& key, Clip clip);
    float gain(const std::string& group) const;
    bool routed(SoundId id) const { return valid(id) && clips_[id - 1].routed; }
    void stop_music();
    bool advance(std::int16_t* out);

    MidiSink* sink_ = nullptr;
    SoundSink* sounds_ = nullptr;
    std::unique_ptr<Synth> live_;
    std::unique_ptr<Synth> song_;
    Bytes font_;
    std::vector<Clip> clips_;
    std::unordered_map<std::string, SoundId> keys_;
    std::unordered_map<std::string, float> volumes_;
    std::vector<Voice> voices_;
    std::vector<std::int32_t> accumulator_;
    Stream stream_;
    SoundId music_ = 0;
    float music_volume_ = 1.0f;
    bool music_paused_ = false;
    bool audible_ = true;
    bool use_fm_ = false;
};

}
