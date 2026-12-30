#include "common.hpp"

#include <cstring>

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
    wrenSetSlotDouble(vm, 0, lo + static_cast<double>(vm_of(vm).host().random.below(span)));
}

void random_hash(WrenVM* vm) {
    double a = 0, b = 0;
    if (require_number(vm, 1, a) && require_number(vm, 2, b)) {
        wrenSetSlotDouble(vm, 0, static_cast<double>(math::Random::hash_unit(static_cast<std::int64_t>(a), static_cast<std::int64_t>(b))));
    }
}

constexpr int kStateWords = 17;

void set_words(WrenVM* vm, const std::uint32_t* words, int count) {
    wrenEnsureSlots(vm, 2);
    wrenSetSlotNewList(vm, 0);
    for (int i = 0; i < count; ++i) {
        for (const std::uint32_t half : {words[i] & 0xFFFFu, words[i] >> 16}) {
            wrenSetSlotDouble(vm, 1, half);
            wrenInsertInList(vm, 0, -1, 1);
        }
    }
}

bool get_words(WrenVM* vm, std::uint32_t* words, int count) {
    wrenEnsureSlots(vm, 3);
    if (wrenGetSlotType(vm, 1) != WREN_TYPE_LIST || wrenGetListCount(vm, 1) != count * 2) return false;
    for (int i = 0; i < count * 2; ++i) {
        wrenGetListElement(vm, 1, i, 2);
        if (wrenGetSlotType(vm, 2) != WREN_TYPE_NUM) return false;
        const double value = wrenGetSlotDouble(vm, 2);
        if (!(value >= 0.0 && value <= 65535.0)) return false;
        const auto half = static_cast<std::uint32_t>(value);
        words[i / 2] = i % 2 ? words[i / 2] | half << 16 : half;
    }
    return true;
}

void random_state(WrenVM* vm) {
    static_assert(sizeof(math::Random::State) == kStateWords * sizeof(std::uint32_t));
    std::uint32_t words[kStateWords];
    std::memcpy(words, &vm_of(vm).host().random.state(), sizeof words);
    set_words(vm, words, kStateWords);
}

void random_set_state(WrenVM* vm) {
    std::uint32_t words[kStateWords];
    if (!get_words(vm, words, kStateWords)) return fail(vm, "Random.state needs the list it gave");
    math::Random::State state;
    std::memcpy(&state, words, sizeof state);
    vm_of(vm).host().random.set_state(state);
}

void random_words(WrenVM* vm) {
    double seed = 0;
    if (!require_number(vm, 1, seed)) return;
    if (!(seed > -9.0e18 && seed < 9.0e18)) return fail(vm, "seed is out of range");
    std::uint32_t words[4];
    for (unsigned i = 0; i < 4; ++i) words[i] = static_cast<std::uint32_t>(math::Random::hash64(static_cast<std::uint64_t>(static_cast<std::int64_t>(seed)), i) >> 32);
    set_words(vm, words, 4);
}

void random_step(WrenVM* vm) {
    std::uint32_t s[4];
    if (!get_words(vm, s, 4)) return fail(vm, "not an Rng state");
    const std::uint32_t out = s[0] + s[3];
    math::xoshiro128_advance(s);
    for (int i = 0; i < 8; ++i) {
        wrenSetSlotDouble(vm, 2, (s[i / 2] >> (i % 2 * 16)) & 0xFFFFu);
        wrenSetListElement(vm, 1, i, 2);
    }
    wrenSetSlotDouble(vm, 0, out >> 8);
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
        table.add(true, "Random", "words_(_)", random_words);
        table.add(true, "Random", "step_(_)", random_step);
}

}
