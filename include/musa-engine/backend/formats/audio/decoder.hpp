#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "musa-engine/common/result/result.hpp"

namespace musa::assets {

class AudioDecoder {
public:
    virtual ~AudioDecoder() = default;
    virtual int rate() const = 0;
    virtual std::size_t read(std::int16_t* stereo, std::size_t frames) = 0;
    virtual void rewind() = 0;
};

Result<std::unique_ptr<AudioDecoder>> open_wav(std::vector<std::uint8_t> bytes);
Result<std::unique_ptr<AudioDecoder>> open_ogg(std::vector<std::uint8_t> bytes);
Result<std::unique_ptr<AudioDecoder>> open_mp3(std::vector<std::uint8_t> bytes);
Result<std::unique_ptr<AudioDecoder>> open_audio(std::vector<std::uint8_t> bytes);
bool is_midi(std::span<const std::uint8_t> bytes);

}
