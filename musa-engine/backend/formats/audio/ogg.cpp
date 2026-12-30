#include "musa-engine/backend/formats/audio/decoder.hpp"

#include <climits>

#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

namespace musa::assets {

namespace {

class Ogg final : public AudioDecoder {
public:
    explicit Ogg(std::vector<std::uint8_t> bytes) : bytes_{std::move(bytes)} {}
    ~Ogg() override {
        if (vorbis_) stb_vorbis_close(vorbis_);
    }

    bool open() {
        int error = 0;
        vorbis_ = stb_vorbis_open_memory(bytes_.data(), static_cast<int>(bytes_.size()), &error, nullptr);
        if (vorbis_) rate_ = static_cast<int>(stb_vorbis_get_info(vorbis_).sample_rate);
        return vorbis_ != nullptr && rate_ > 0;
    }

    int rate() const override { return rate_; }
    void rewind() override { stb_vorbis_seek_start(vorbis_); }

    std::size_t read(std::int16_t* stereo, std::size_t frames) override {
        const int got = stb_vorbis_get_samples_short_interleaved(vorbis_, 2, stereo, static_cast<int>(frames * 2));
        return got > 0 ? static_cast<std::size_t>(got) : 0;
    }

private:
    std::vector<std::uint8_t> bytes_;
    stb_vorbis* vorbis_ = nullptr;
    int rate_ = 0;
};

}

Result<std::unique_ptr<AudioDecoder>> open_ogg(std::vector<std::uint8_t> bytes) {
    if (bytes.size() > INT_MAX) return failure("OGG file is too large");
    auto decoder = std::make_unique<Ogg>(std::move(bytes));
    if (!decoder->open()) return failure("not an Ogg Vorbis file");
    return decoder;
}

}
