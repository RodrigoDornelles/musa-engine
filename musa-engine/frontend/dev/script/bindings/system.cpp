#include "common.hpp"

#if defined(MUSA_WREN_ARENA)
extern "C" std::uint32_t wrenArenaTotal();
extern "C" std::uint32_t wrenArenaFree();
#endif

namespace musa::script {

namespace {

void set_bytes(WrenVM* vm, std::size_t bytes) { wrenSetSlotDouble(vm, 0, static_cast<double>(bytes)); }

void core_option(WrenVM* vm) {
    const auto* options = vm_of(vm).host().core_options;
    if (!options || wrenGetSlotType(vm, 1) != WREN_TYPE_STRING) return wrenSetSlotNull(vm, 0);
    const auto found = options->find(wrenGetSlotString(vm, 1));
    if (found == options->end()) return wrenSetSlotNull(vm, 0);
    wrenSetSlotBytes(vm, 0, found->second.data(), found->second.size());
}

void set_core_option(WrenVM* vm) {
    auto* options = vm_of(vm).host().core_options;
    const WrenType type = wrenGetSlotType(vm, 2);
    if (wrenGetSlotType(vm, 1) != WREN_TYPE_STRING || (type != WREN_TYPE_STRING && type != WREN_TYPE_NUM)) {
        return fail(vm, "core option needs a string name and a string or number value");
    }
    if (options) {
        std::string value = type == WREN_TYPE_STRING ? std::string{wrenGetSlotString(vm, 2)} : std::to_string(static_cast<long long>(wrenGetSlotDouble(vm, 2)));
        (*options)[wrenGetSlotString(vm, 1)] = std::move(value);
    }
    wrenSetSlotNull(vm, 0);
}

void musa_device_name(WrenVM* vm) {
    const std::string& name = vm_of(vm).host().device;
    wrenSetSlotBytes(vm, 0, name.data(), name.size());
}

void musa_total_memory(WrenVM* vm) {
#if defined(MUSA_WREN_ARENA)
    set_bytes(vm, wrenArenaTotal());
#else
    const std::size_t limit = vm_of(vm).host().vm_limit;
    if (!limit) return wrenSetSlotNull(vm, 0);
    set_bytes(vm, limit);
#endif
}

void musa_used_memory(WrenVM* vm) {
#if defined(MUSA_WREN_ARENA)
    set_bytes(vm, wrenArenaTotal() - wrenArenaFree());
#else
    set_bytes(vm, vm_of(vm).host().vm_used);
#endif
}

void musa_free_memory(WrenVM* vm) {
#if defined(MUSA_WREN_ARENA)
    set_bytes(vm, wrenArenaFree());
#else
    const Host& host = vm_of(vm).host();
    if (!host.vm_limit) return wrenSetSlotNull(vm, 0);
    set_bytes(vm, host.vm_limit > host.vm_used ? host.vm_limit - host.vm_used : 0);
#endif
}

}

void register_system(Table& table) {
    table.add(true, "CoreOption", "[_]", core_option);
    table.add(true, "CoreOption", "[_]=(_)", set_core_option);
    table.add(true, "Musa", "deviceName", musa_device_name);
    table.add(true, "Musa", "totalVmMemory", musa_total_memory);
    table.add(true, "Musa", "usedVmMemory", musa_used_memory);
    table.add(true, "Musa", "freeVmMemory", musa_free_memory);
}

}
