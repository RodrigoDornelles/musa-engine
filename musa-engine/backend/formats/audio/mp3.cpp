#include "musa-engine/backend/formats/audio/decoder.hpp"

#include <algorithm>
#include <climits>

#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"

namespace musa::assets {

namespace {

class Mp3 final : public AudioDecoder {
public:
    explicit Mp3(std::vector<std::uint8_t> bytes) : bytes_{std::move(bytes)} { mp3dec_init(&decoder_); }

    bool open() { return fill(); }
    int rate() const override { return rate_; }

    void rewind() override {
        mp3dec_init(&decoder_);
        at_ = 0;
        pending_ = used_ = 0;
    }

    std::size_t read(std::int16_t* stereo, std::size_t frames) override {
        std::size_t done = 0;
        while (done < frames) {
            if (used_ == pending_ && !fill()) break;
            for (; done < frames && used_ < pending_; ++done, ++used_) {
                stereo[done * 2] = pcm_[used_ * channels_];
                stereo[done * 2 + 1] = pcm_[used_ * channels_ + (channels_ - 1)];
            }
        }
        return done;
    }

private:
    bool fill() {
        while (at_ < bytes_.size()) {
            mp3dec_frame_info_t info{};
            const int samples = mp3dec_decode_frame(&decoder_, bytes_.data() + at_, static_cast<int>(bytes_.size() - at_), pcm_, &info);
            if (info.frame_bytes <= 0) break;
            at_ += static_cast<std::size_t>(info.frame_bytes);
            if (samples <= 0) continue;
            pending_ = static_cast<std::size_t>(samples);
            used_ = 0;
            channels_ = info.channels == 2 ? 2 : 1;
            if (!rate_) rate_ = info.hz;
            return true;
        }
        return false;
    }

    std::vector<std::uint8_t> bytes_;
    mp3dec_t decoder_{};
    mp3d_sample_t pcm_[MINIMP3_MAX_SAMPLES_PER_FRAME]{};
    std::size_t at_ = 0;
    std::size_t pending_ = 0;
    std::size_t used_ = 0;
    std::size_t channels_ = 2;
    int rate_ = 0;
};

}

Result<std::unique_ptr<AudioDecoder>> open_mp3(std::vector<std::uint8_t> bytes) {
    if (bytes.size() > INT_MAX) return failure("MP3 file is too large");
    auto decoder = std::make_unique<Mp3>(std::move(bytes));
    if (!decoder->open()) return failure("not an MP3 file");
    return decoder;
}

}
