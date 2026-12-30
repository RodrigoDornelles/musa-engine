#include "musa-engine/backend/formats/audio/decoder.hpp"

#include <string_view>

namespace musa::assets {

namespace {

std::string_view head(std::span<const std::uint8_t> bytes) { return {reinterpret_cast<const char*>(bytes.data()), bytes.size()}; }

}

bool is_midi(std::span<const std::uint8_t> bytes) {
    const std::string_view text = head(bytes);
    return text.starts_with("MThd") || text.starts_with("XMF_") || (text.starts_with("RIFF") && text.size() >= 12 && text.substr(8, 4) == "RMID");
}

Result<std::unique_ptr<AudioDecoder>> open_audio(std::vector<std::uint8_t> bytes) {
    const std::string_view text = head(bytes);
    if (text.starts_with("RIFF") && text.size() >= 12 && text.substr(8, 4) == "WAVE") return open_wav(std::move(bytes));
    if (text.starts_with("OggS")) return open_ogg(std::move(bytes));
    if (text.starts_with("ID3") || (bytes.size() > 2 && bytes[0] == 0xFF && (bytes[1] & 0xE0) == 0xE0)) return open_mp3(std::move(bytes));
    return failure("unknown audio format (wav, ogg or mp3 expected)");
}

}
