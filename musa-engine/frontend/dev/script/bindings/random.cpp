#include "common.hpp"

namespace musa::script {

namespace {

void random_seed(WrenVM* vm) {
    double v = 0;
    if (require_number(vm, 1, v)) vm_of(vm).host().random.reseed(static_cast<std::uint64_t>(static_cast<std::int64_t>(v)));
}

void random_unit(WrenVM* vm) { wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().random.unit())); }

void random_range(WrenVM* vm) {
    double lo = 0, hi = 0;
    if (require_number(vm, 1, lo) && require_number(vm, 2, hi)) {
        wrenSetSlotDouble(vm, 0, static_cast<double>(vm_of(vm).host().random.range(static_cast<float>(lo), static_cast<float>(hi))));
    }
}

void random_integer(WrenVM* vm) {
    double lo = 0, hi = 0;
    if (!require_number(vm, 1, lo) || !require_number(vm, 2, hi)) return;
    const auto span = static_cast<std::uint32_t>(hi - lo) + 1u;
    wrenSetSlotDouble(vm, 0, lo + static_cast<double>(vm_of(vm).host().random.next() % span));
}

void random_hash(WrenVM* vm) {
    double a = 0, b = 0;
    if (require_number(vm, 1, a) && require_number(vm, 2, b)) {
        wrenSetSlotDouble(vm, 0, static_cast<double>(math::Random::hash_unit(static_cast<std::int64_t>(a), static_cast<std::int64_t>(b))));
    }
}

void random_state(WrenVM* vm) {
    const std::uint64_t s = vm_of(vm).host().random.state();
    wrenEnsureSlots(vm, 2);
    wrenSetSlotNewList(vm, 0);
    wrenSetSlotDouble(vm, 1, static_cast<double>(s >> 32));
    wrenInsertInList(vm, 0, -1, 1);
    wrenSetSlotDouble(vm, 1, static_cast<double>(s & 0xffffffffu));
    wrenInsertInList(vm, 0, -1, 1);
}

void random_set_state(WrenVM* vm) {
    wrenEnsureSlots(vm, 3);
    if (wrenGetSlotType(vm, 1) != WREN_TYPE_LIST || wrenGetListCount(vm, 1) != 2) return fail(vm, "Random.state needs the list it gave");
    wrenGetListElement(vm, 1, 0, 2);
    const auto hi = static_cast<std::uint64_t>(wrenGetSlotDouble(vm, 2));
    wrenGetListElement(vm, 1, 1, 2);
    const auto lo = static_cast<std::uint64_t>(wrenGetSlotDouble(vm, 2));
    vm_of(vm).host().random.set_state((hi << 32) | lo);
}

}

void register_random(Table& table) {
        table.add(true, "Random", "seed(_)", random_seed);
        table.add(true, "Random", "unit", random_unit);
        table.add(true, "Random", "range(_,_)", random_range);
        table.add(true, "Random", "integer(_,_)", random_integer);
        table.add(true, "Random", "hash(_,_)", random_hash);
        table.add(true, "Random", "state", random_state);
        table.add(true, "Random", "state=(_)", random_set_state);
}

}
