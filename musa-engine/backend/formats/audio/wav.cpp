#include "musa-engine/backend/formats/audio/decoder.hpp"

#include <algorithm>

#include "musa-engine/backend/formats/reader.hpp"

namespace musa::assets {

namespace {

class Wav final : public AudioDecoder {
public:
    Wav(std::vector<std::uint8_t> bytes, std::size_t data, std::size_t frames, int rate, unsigned channels, unsigned bits)
        : bytes_{std::move(bytes)}, data_{data}, frames_{frames}, rate_{rate}, channels_{channels}, bits_{bits} {}

    int rate() const override { return rate_; }
    void rewind() override { at_ = 0; }

    std::size_t read(std::int16_t* stereo, std::size_t frames) override {
        frames = std::min(frames, frames_ - at_);
        const std::size_t stride = channels_ * bits_ / 8;
        for (std::size_t i = 0; i < frames; ++i) {
            const std::uint8_t* at = bytes_.data() + data_ + (at_ + i) * stride;
            for (unsigned side = 0; side < 2; ++side) {
                const unsigned channel = channels_ == 2 ? side : 0;
                stereo[i * 2 + side] = bits_ == 8 ? static_cast<std::int16_t>((at[channel] - 128) * 256)
                                                  : static_cast<std::int16_t>(at[channel * 2] | (at[channel * 2 + 1] << 8));
            }
        }
        at_ += frames;
        return frames;
    }

private:
    std::vector<std::uint8_t> bytes_;
    std::size_t data_;
    std::size_t frames_;
    std::size_t at_ = 0;
    int rate_;
    unsigned channels_;
    unsigned bits_;
};

}

Result<std::unique_ptr<AudioDecoder>> open_wav(std::vector<std::uint8_t> bytes) {
    Reader in{bytes};
    unsigned format = 0, channels = 0, bits = 0;
    std::uint32_t rate = 0;
    for (std::size_t at = 12; at + 8 <= bytes.size();) {
        const std::uint32_t id = in.u32(at);
        const std::size_t size = in.u32(at + 4, false);
        const std::size_t body = at + 8;
        if (id == 0x666d7420u) {
            format = in.u16(body, false);
            channels = in.u16(body + 2, false);
            rate = in.u32(body + 4, false);
            bits = in.u16(body + 14, false);
        } else if (id == 0x64617461u) {
            if (!in.ok || (format != 1 && format != 0xFFFE) || (channels != 1 && channels != 2) || (bits != 8 && bits != 16) || rate < 4000 || rate > 192000) {
                return failure("only 8 or 16 bit PCM WAV, mono or stereo, is supported");
            }
            const std::size_t frames = std::min(size, bytes.size() - body) / (channels * bits / 8);
            if (!frames) return failure("empty WAV file");
            return std::make_unique<Wav>(std::move(bytes), body, frames, static_cast<int>(rate), channels, bits);
        }
        at = body + size + (size & 1);
    }
    return failure("WAV file has no data");
}

}
