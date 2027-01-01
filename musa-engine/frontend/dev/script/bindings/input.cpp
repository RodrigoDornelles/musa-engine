#include "common.hpp"

namespace musa::script {

namespace {

bool player_and(WrenVM* vm, unsigned& player, double& second) {
    double p = 0;
    if (!require_number(vm, 1, p) || !require_number(vm, 2, second)) return false;
    if (p < 0 || p >= kMaxPlayers) {
        fail(vm, "player out of range");
        return false;
    }
    player = static_cast<unsigned>(p);
    return true;
}

void input_held(WrenVM* vm) {
    unsigned p;
    double b;
    if (player_and(vm, p, b)) wrenSetSlotBool(vm, 0, vm_of(vm).host().input.pads[p].held(static_cast<unsigned>(b)));
}

void input_pressed(WrenVM* vm) {
    unsigned p;
    double b;
    if (!player_and(vm, p, b)) return;
    Host& host = vm_of(vm).host();
    wrenSetSlotBool(vm, 0, host.input.pads[p].held(static_cast<unsigned>(b)) && !host.previous_input.pads[p].held(static_cast<unsigned>(b)));
}

void input_released(WrenVM* vm) {
    unsigned p;
    double b;
    if (!player_and(vm, p, b)) return;
    Host& host = vm_of(vm).host();
    wrenSetSlotBool(vm, 0, !host.input.pads[p].held(static_cast<unsigned>(b)) && host.previous_input.pads[p].held(static_cast<unsigned>(b)));
}

void input_axis(WrenVM* vm) {
    unsigned p;
    double a;
    if (!player_and(vm, p, a)) return;
    if (a < 0 || a >= kAxisCount) return fail(vm, "axis out of range");
    wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().input.pads[p].axes[static_cast<unsigned>(a)]) / 32767.0);
}

void input_mouse_x(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().input.mouse.x); }

void input_mouse_y(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().input.mouse.y); }

void input_mouse_moved(WrenVM* vm) { wrenSetSlotBool(vm, 0, vm_of(vm).host().input.mouse.moved); }

void input_mouse_wheel(WrenVM* vm) { wrenSetSlotDouble(vm, 0, vm_of(vm).host().input.mouse.wheel); }

bool mouse_button(WrenVM* vm, unsigned& button) {
    double value = 0;
    if (!require_number(vm, 1, value)) return false;
    if (value < 0 || value >= kMouseButtonCount) {
        fail(vm, "mouse button out of range");
        return false;
    }
    button = static_cast<unsigned>(value);
    return true;
}

void input_mouse_held(WrenVM* vm) {
    unsigned b;
    if (mouse_button(vm, b)) wrenSetSlotBool(vm, 0, vm_of(vm).host().input.mouse.held(b));
}

void input_mouse_pressed(WrenVM* vm) {
    unsigned b;
    if (!mouse_button(vm, b)) return;
    Host& host = vm_of(vm).host();
    wrenSetSlotBool(vm, 0, host.input.mouse.held(b) && !host.previous_input.mouse.held(b));
}

void input_mouse_released(WrenVM* vm) {
    unsigned b;
    if (!mouse_button(vm, b)) return;
    Host& host = vm_of(vm).host();
    wrenSetSlotBool(vm, 0, !host.input.mouse.held(b) && host.previous_input.mouse.held(b));
}

}

void register_input(Table& table) {
        table.add(true, "Input", "held(_,_)", input_held);
        table.add(true, "Input", "pressed(_,_)", input_pressed);
        table.add(true, "Input", "released(_,_)", input_released);
        table.add(true, "Input", "axis(_,_)", input_axis);
        table.add(true, "Input", "mouseX", input_mouse_x);
        table.add(true, "Input", "mouseY", input_mouse_y);
        table.add(true, "Input", "mouseMoved", input_mouse_moved);
        table.add(true, "Input", "mouseWheel", input_mouse_wheel);
        table.add(true, "Input", "mouseHeld(_)", input_mouse_held);
        table.add(true, "Input", "mousePressed(_)", input_mouse_pressed);
        table.add(true, "Input", "mouseReleased(_)", input_mouse_released);
}

}
