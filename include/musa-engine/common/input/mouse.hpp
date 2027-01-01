#pragma once

#include <algorithm>
#include <cstdlib>

#include "musa-engine/common/input/input.hpp"

namespace musa {

struct MouseSample {
    int delta_x = 0;
    int delta_y = 0;
    int pointer_x = 0;
    int pointer_y = 0;
    bool touch = false;
    bool left = false;
    bool right = false;
    bool wheel_up = false;
    bool wheel_down = false;
};

class MouseTracker {
public:
    MouseState apply(const MouseSample& sample, int width, int height) {
        if (!started_) {
            started_ = true;
            x_ = width / 2;
            y_ = height / 2;
        }
        const int before_x = x_, before_y = y_;
        const bool valid = sample.pointer_x >= -kEdge && sample.pointer_y >= -kEdge;
        const bool changed = sample.pointer_x != pointer_x_ || sample.pointer_y != pointer_y_ || (sample.touch && !touch_);
        if (valid && changed) {
            x_ = to_screen(sample.pointer_x, width);
            y_ = to_screen(sample.pointer_y, height);
        } else if (std::abs(sample.pointer_x) < kEdge && std::abs(sample.pointer_y) < kEdge) {
            x_ += sample.delta_x;
            y_ += sample.delta_y;
        }
        x_ = std::clamp(x_, 0, width - 1);
        y_ = std::clamp(y_, 0, height - 1);
        pointer_x_ = sample.pointer_x;
        pointer_y_ = sample.pointer_y;
        touch_ = sample.touch;

        MouseState state;
        state.x = static_cast<std::int16_t>(x_);
        state.y = static_cast<std::int16_t>(y_);
        state.wheel = static_cast<std::int8_t>((sample.wheel_up ? 1 : 0) - (sample.wheel_down ? 1 : 0));
        state.buttons = static_cast<std::uint8_t>((sample.left || sample.touch ? 1u : 0u) | (sample.right ? 2u : 0u));
        state.moved = x_ != before_x || y_ != before_y;
        return state;
    }

private:
    static constexpr int kEdge = 0x7fff;

    static int to_screen(int value, int size) { return static_cast<int>(((static_cast<long long>(value) + kEdge) * size + kEdge) / (2 * kEdge)); }

    bool started_ = false;
    bool touch_ = false;
    int x_ = 0;
    int y_ = 0;
    int pointer_x_ = 0;
    int pointer_y_ = 0;
};

}
