#pragma once

#include <cstdint>

namespace musa::audio::dreamcast {

class Reverb {
public:
    Reverb() = default;
    ~Reverb();
    Reverb(const Reverb&) = delete;
    Reverb& operator=(const Reverb&) = delete;

    bool open();
    void send(int chip, unsigned depth);

private:
    std::uint32_t memory_ = 0;
};

}
