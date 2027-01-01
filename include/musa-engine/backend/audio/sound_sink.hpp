#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace musa::audio {

class SoundSink {
public:
    virtual ~SoundSink() = default;

    virtual bool store(std::uint32_t id, std::span<const std::int16_t> stereo, unsigned rate) = 0;
    virtual void play(std::uint32_t id, const std::string& group, float volume, float pan, float pitch, bool loop, std::size_t limit) = 0;
    virtual void adjust(std::uint32_t id, float volume, float pan, float pitch) = 0;
    virtual void stop(std::uint32_t id) = 0;
    virtual void pause(std::uint32_t id, bool paused) = 0;
    virtual void loop(std::uint32_t id, bool value) = 0;
    virtual void level(const std::string& group, float gain) = 0;
};

}
