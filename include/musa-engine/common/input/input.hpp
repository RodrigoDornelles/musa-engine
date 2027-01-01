#pragma once

#include <array>
#include <cstdint>

namespace musa {

inline constexpr unsigned kMaxPlayers = 4;
inline constexpr unsigned kButtonCount = 16;
inline constexpr unsigned kAxisCount = 4;

struct PadState {
    std::uint16_t buttons = 0;
    std::array<std::int16_t, kAxisCount> axes{};

    bool operator==(const PadState&) const = default;
    bool held(unsigned button) const { return button < kButtonCount && (buttons >> button) & 1u; }
};

inline constexpr unsigned kMouseButtonCount = 2;

struct MouseState {
    std::int16_t x = 0;
    std::int16_t y = 0;
    std::int8_t wheel = 0;
    std::uint8_t buttons = 0;
    bool moved = false;

    bool operator==(const MouseState&) const = default;
    bool held(unsigned button) const { return button < kMouseButtonCount && (buttons >> button) & 1u; }
};

struct InputFrame {
    std::array<PadState, kMaxPlayers> pads{};
    MouseState mouse{};
};

}
