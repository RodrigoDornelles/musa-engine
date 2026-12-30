#include "musa-engine/backend/formats/audio/midicsv.hpp"

#include <algorithm>
#include <charconv>
#include <string>

namespace musa::assets {

namespace {

struct Kind {
    std::string_view name;
    std::uint8_t status;
    std::array<int, 2> limits;
    unsigned values;
};

constexpr Kind kKinds[] = {
    {"note_off_c", 0x80, {127, 127}, 2}, {"note_on_c", 0x90, {127, 127}, 2},          {"poly_aftertouch_c", 0xA0, {127, 127}, 2},
    {"control_c", 0xB0, {127, 127}, 2},  {"program_c", 0xC0, {127, 0}, 1},            {"channel_aftertouch_c", 0xD0, {127, 0}, 1},
    {"pitch_bend_c", 0xE0, {16383, 0}, 1},
};

constexpr std::string_view kIgnored[] = {
    "header",        "start_track",      "end_track",    "end_of_file", "title_t",      "copyright_t", "instrument_name_t", "marker_t",
    "cue_point_t",   "lyric_t",          "text_t",       "tempo",       "time_signature", "key_signature", "smpte_offset",  "sequence_number",
    "channel_prefix", "midi_port",       "sequencer_specific", "unknown_meta_event",
};

std::string_view next_field(std::string_view& line) {
    const std::size_t comma = line.find(',');
    std::string_view field = line.substr(0, comma);
    line = comma == std::string_view::npos ? std::string_view{} : line.substr(comma + 1);
    const std::size_t first = field.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) return {};
    return field.substr(first, field.find_last_not_of(" \t\r") - first + 1);
}

bool number(std::string_view field, int high, int& out) {
    const auto [end, error] = std::from_chars(field.data(), field.data() + field.size(), out);
    return !field.empty() && error == std::errc{} && end == field.data() + field.size() && out >= 0 && out <= high;
}

}

Result<std::vector<MidiMessage>> parse_midicsv(std::string_view text) {
    std::vector<MidiMessage> messages;
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        const std::string_view whole = text.substr(0, end);
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
        const std::size_t first = whole.find_first_not_of(" \t\r");
        if (first == std::string_view::npos || whole[first] == '#' || whole[first] == ';') continue;
        const auto bad = [&](const char* why) { return failure(std::string{why} + " in \"" + std::string{whole} + "\""); };

        std::string_view line = whole;
        std::string_view type = next_field(line);
        int skipped = 0;
        if (number(type, 0x7FFFFFFF, skipped)) {
            if (!number(next_field(line), 0x7FFFFFFF, skipped)) return bad("bad time");
            type = next_field(line);
        }
        std::string name{type};
        for (char& c : name) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        if (std::find(std::begin(kIgnored), std::end(kIgnored), name) != std::end(kIgnored)) continue;
        const Kind* kind = std::find_if(std::begin(kKinds), std::end(kKinds), [&](const Kind& k) { return k.name == name; });
        if (kind == std::end(kKinds)) return bad("unsupported record");

        int channel = 0;
        if (!number(next_field(line), 15, channel)) return bad("channel must be 0..15");
        int values[2]{};
        for (unsigned i = 0; i < kind->values; ++i) {
            if (!number(next_field(line), kind->limits[i], values[i])) return bad("value out of range");
        }
        if (!line.empty()) return bad("too many fields");

        MidiMessage message;
        message.bytes[0] = static_cast<std::uint8_t>(kind->status | channel);
        if (kind->status == 0xE0) {
            values[1] = values[0] >> 7;
            values[0] &= 0x7F;
        }
        message.bytes[1] = static_cast<std::uint8_t>(values[0]);
        message.bytes[2] = static_cast<std::uint8_t>(values[1]);
        message.size = kind->status == 0xC0 || kind->status == 0xD0 ? 2 : 3;
        messages.push_back(message);
    }
    return messages;
}

}
