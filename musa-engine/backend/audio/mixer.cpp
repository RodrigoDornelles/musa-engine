#include "musa-engine/backend/audio/mixer.hpp"

#include <algorithm>

namespace musa::audio {

namespace {

constexpr unsigned kRampFrames = kSampleRate / 100;

#if defined(MUSA_SOUND_DIVISOR)
constexpr std::size_t kStoreDivisor = MUSA_SOUND_DIVISOR;
#else
constexpr std::size_t kStoreDivisor = 1;
#endif

double rate_of(float pitch) { return static_cast<double>(std::clamp(pitch, 0.05f, 8.0f)) / kStoreDivisor; }

std::pair<float, float> balance(float volume, float pan) {
    const float level = std::clamp(volume, 0.0f, 1.0f);
    const float side = std::clamp(pan, -1.0f, 1.0f);
    return {level * std::min(1.0f, 1.0f - side), level * std::min(1.0f, 1.0f + side)};
}

}

Result<void> Mixer::configure(bool use_fm, std::vector<std::uint8_t> soundfont) {
    use_fm_ = use_fm;
    if (soundfont.empty()) return {};
    font_ = std::make_shared<const std::vector<std::uint8_t>>(std::move(soundfont));
    auto ready = live();
    if (!ready) return std::unexpected{ready.error()};
    return {};
}

Result<Synth*> Mixer::live() {
    if (!live_) {
        auto created = Synth::create(use_fm_, font_);
        if (!created) return std::unexpected{created.error()};
        live_ = std::move(*created);
    }
    return live_.get();
}

SoundId Mixer::find(const std::string& key, bool stream) const {
    const auto found = keys_.find((stream ? "s:" : "p:") + key);
    return found == keys_.end() ? 0 : found->second;
}

Result<SoundId> Mixer::keep(const std::string& key, Clip clip) {
    if (clips_.size() >= kMaxSounds) return failure("too many sounds, create them once in setup()");
    clips_.push_back(std::move(clip));
    const auto id = static_cast<SoundId>(clips_.size());
    Clip& kept = clips_.back();
    if (sounds_ && kept.samples && sounds_->store(id, *kept.samples, static_cast<unsigned>(kSampleRate / kStoreDivisor))) {
        kept.samples.reset();
        kept.routed = true;
    }
    if (!key.empty()) keys_.emplace(key, id);
    return id;
}

Result<SoundId> Mixer::add(std::vector<std::int16_t> stereo) {
    Clip clip;
    if constexpr (kStoreDivisor > 1) {
        const std::size_t frames = stereo.size() / 2 / kStoreDivisor;
        for (std::size_t i = 0; i < frames; ++i) {
            for (std::size_t side = 0; side < 2; ++side) {
                int sum = 0;
                for (std::size_t k = 0; k < kStoreDivisor; ++k) sum += stereo[(i * kStoreDivisor + k) * 2 + side];
                stereo[i * 2 + side] = static_cast<std::int16_t>(sum / static_cast<int>(kStoreDivisor));
            }
        }
        stereo.resize(frames * 2);
    }
    stereo.shrink_to_fit();
    clip.samples = std::make_shared<const std::vector<std::int16_t>>(std::move(stereo));
    return keep({}, std::move(clip));
}

Result<SoundId> Mixer::load(const std::string& key, std::vector<std::uint8_t> bytes, bool stream) {
    if (const SoundId id = find(key, stream)) return id;
    Clip clip;
    clip.midi = assets::is_midi(bytes);
    if (clip.midi || stream) {
        if (!stream) return failure("a MIDI file only plays on the music channel");
        clip.file = std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes));
        if (!clip.midi) {
            if (auto decoder = assets::open_audio(*clip.file); !decoder) return std::unexpected{decoder.error()};
        }
    } else {
        auto decoder = assets::open_audio(std::move(bytes));
        if (!decoder) return std::unexpected{decoder.error()};
        const auto rate = static_cast<double>((*decoder)->rate());
        std::vector<std::int16_t> source, block(4096 * 2);
        while (const std::size_t got = (*decoder)->read(block.data(), 4096)) {
            source.insert(source.end(), block.begin(), block.begin() + static_cast<std::ptrdiff_t>(got * 2));
            if (static_cast<double>(source.size() / 2) > rate * 60.0) return failure("longer than 60 seconds, use the music channel");
        }
        const std::size_t length = source.size() / 2;
        if (!length) return failure("empty audio file");
        const double step = rate * kStoreDivisor / kSampleRate;
        const auto frames = static_cast<std::size_t>(static_cast<double>(length) / step);
        std::vector<std::int16_t> out(frames * 2);
        for (std::size_t i = 0; i < frames; ++i) {
            const double at = static_cast<double>(i) * step;
            const auto index = std::min(static_cast<std::size_t>(at), length - 1);
            const auto after = std::min(index + 1, length - 1);
            const double blend = at - static_cast<double>(index);
            for (std::size_t side = 0; side < 2; ++side) {
                out[i * 2 + side] = static_cast<std::int16_t>(source[index * 2 + side] + (source[after * 2 + side] - source[index * 2 + side]) * blend);
            }
        }
        clip.samples = std::make_shared<const std::vector<std::int16_t>>(std::move(out));
    }
    return keep((stream ? "s:" : "p:") + key, std::move(clip));
}

void Mixer::play(SoundId id, const Play& how) {
    if (!audible_ || !valid(id) || !how.limit) return;
    if (routed(id)) return sounds_->play(id, how.group, how.volume, how.pan, how.pitch, how.loop, how.limit);
    if (!clips_[id - 1].samples) return;
    const auto in_group = [&](const Voice& voice) { return voice.group == how.group; };
    while (static_cast<std::size_t>(std::count_if(voices_.begin(), voices_.end(), in_group)) >= how.limit) {
        voices_.erase(std::find_if(voices_.begin(), voices_.end(), in_group));
    }
    if (voices_.size() >= kMaxVoices) {
        const auto finite = std::find_if(voices_.begin(), voices_.end(), [](const Voice& voice) { return !voice.loop; });
        voices_.erase(finite != voices_.end() ? finite : voices_.begin());
    }
    const auto [left, right] = balance(how.volume, how.pan);
    voices_.push_back({id, how.group, clips_[id - 1].samples, 0.0, rate_of(how.pitch), left, right, how.loop, false});
}

Result<void> Mixer::music(SoundId id, float volume, bool repeat) {
    if (music_ && music_ == id && !(stream_.decoder == nullptr && song_ && song_->done())) return {};
    stop_music();
    if (!valid(id) || !clips_[id - 1].file) return failure("no such music");
    const Clip& clip = clips_[id - 1];
    if (clip.midi) {
        if (!song_) {
            auto created = Synth::create(use_fm_, font_);
            if (!created) return std::unexpected{created.error()};
            song_ = std::move(*created);
        }
        if (auto ok = song_->play(clip.file, repeat); !ok) return ok;
    } else {
        auto decoder = assets::open_audio(*clip.file);
        if (!decoder) return std::unexpected{decoder.error()};
        stream_.decoder = std::move(*decoder);
        stream_.loop = repeat;
    }
    music_ = id;
    music_volume_ = std::clamp(volume, 0.0f, 1.0f);
    return {};
}

void Mixer::stop_music() {
    stream_ = {};
    if (song_) song_->stop();
    music_ = 0;
    music_paused_ = false;
}

void Mixer::adjust(SoundId id, float volume, float pan, float pitch) {
    if (routed(id)) return sounds_->adjust(id, volume, pan, pitch);
    const auto [left, right] = balance(volume, pan);
    for (Voice& voice : voices_) {
        if (voice.id != id) continue;
        voice.target_left = left;
        voice.target_right = right;
        voice.target_step = rate_of(pitch);
        voice.ramp = kRampFrames;
    }
}

void Mixer::stop(SoundId id) {
    if (routed(id)) return sounds_->stop(id);
    std::erase_if(voices_, [&](const Voice& voice) { return voice.id == id; });
    if (music_ == id) stop_music();
}

void Mixer::pause(SoundId id, bool paused) {
    if (routed(id)) return sounds_->pause(id, paused);
    for (Voice& voice : voices_) {
        if (voice.id == id) voice.paused = paused;
    }
    if (music_ == id) music_paused_ = paused;
}

void Mixer::loop(SoundId id, bool value) {
    if (routed(id)) return sounds_->loop(id, value);
    for (Voice& voice : voices_) {
        if (voice.id == id) voice.loop = value;
    }
    if (music_ != id) return;
    stream_.loop = value;
    if (song_) song_->loop(value);
}

float Mixer::gain(const std::string& group) const {
    const auto found = volumes_.find(group);
    return found == volumes_.end() ? 1.0f : found->second;
}

void Mixer::volume(const std::string& group, float value) {
    volumes_[group] = std::clamp(value, 0.0f, 1.0f);
    if (sounds_) sounds_->level(group, volumes_[group]);
}

Result<void> Mixer::midi(std::span<const std::uint8_t> message) {
    if (!audible_) return {};
    if (sink_) {
        sink_->send(message);
        return {};
    }
#if defined(MUSA_NO_SYNTH)
    return {};
#endif
    auto ready = live();
    if (!ready) return std::unexpected{ready.error()};
    (*ready)->send(message);
    return {};
}

bool Mixer::advance(std::int16_t* out) {
    const double step = static_cast<double>(stream_.decoder->rate()) / kSampleRate;
    while (stream_.phase >= 1.0) {
        std::int16_t frame[2];
        if (!stream_.decoder->read(frame, 1)) {
            if (!stream_.loop) return false;
            stream_.decoder->rewind();
            if (!stream_.decoder->read(frame, 1)) return false;
        }
        std::copy_n(stream_.next, 2, stream_.previous);
        std::copy_n(frame, 2, stream_.next);
        stream_.phase -= 1.0;
    }
    for (int side = 0; side < 2; ++side) out[side] = static_cast<std::int16_t>(stream_.previous[side] + (stream_.next[side] - stream_.previous[side]) * stream_.phase);
    stream_.phase += step;
    return true;
}

void Mixer::render(std::span<std::int16_t> stereo) {
    const std::size_t frames = stereo.size() / 2;
    const float master = gain("master");
    const float music = master * gain("music") * music_volume_;
    accumulator_.assign(frames * 2, 0);
    if (sink_) sink_->level(master * gain("midi"));
    if (live_) live_->mix(accumulator_.data(), frames, master * gain("midi"));
    if (music_ && !music_paused_ && song_ && clips_[music_ - 1].midi) song_->mix(accumulator_.data(), frames, music);
    if (stream_.decoder && !music_paused_) {
        std::int16_t frame[2];
        for (std::size_t i = 0; i < frames; ++i) {
            if (!advance(frame)) {
                stop_music();
                break;
            }
            for (int side = 0; side < 2; ++side) accumulator_[i * 2 + static_cast<std::size_t>(side)] += static_cast<std::int32_t>(static_cast<float>(frame[side]) * music);
        }
    }
    for (Voice& voice : voices_) {
        if (voice.paused) continue;
        const auto length = static_cast<double>(voice.samples->size() / 2);
        const float level = master * gain(voice.group);
        for (std::size_t i = 0; i < frames; ++i, voice.at += voice.step) {
            if (voice.at >= length) {
                if (!voice.loop) break;
                while (voice.at >= length) voice.at -= length;
            }
            if (voice.ramp) {
                const float part = 1.0f / static_cast<float>(voice.ramp);
                voice.left += (voice.target_left - voice.left) * part;
                voice.right += (voice.target_right - voice.right) * part;
                voice.step += (voice.target_step - voice.step) * static_cast<double>(part);
                --voice.ramp;
            }
            const std::size_t at = static_cast<std::size_t>(voice.at) * 2;
            accumulator_[i * 2] += static_cast<std::int32_t>(static_cast<float>((*voice.samples)[at]) * voice.left * level);
            accumulator_[i * 2 + 1] += static_cast<std::int32_t>(static_cast<float>((*voice.samples)[at + 1]) * voice.right * level);
        }
    }
    std::erase_if(voices_, [](const Voice& voice) { return !voice.loop && voice.at >= static_cast<double>(voice.samples->size() / 2); });
    for (std::size_t i = 0; i < frames * 2; ++i) stereo[i] = static_cast<std::int16_t>(std::clamp<std::int32_t>(accumulator_[i], -32768, 32767));
}

}
