#pragma once

#include <cstdint>
#include <span>

namespace musa::audio {

class MidiSink {
public:
    virtual ~MidiSink() = default;

    virtual void send(std::span<const std::uint8_t> message) = 0;
    virtual void level(float gain) = 0;
};

}
