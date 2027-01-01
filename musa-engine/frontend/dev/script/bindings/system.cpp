#include "common.hpp"

#if defined(MUSA_WREN_ARENA)
extern "C" std::uint32_t wrenArenaTotal();
extern "C" std::uint32_t wrenArenaFree();
#endif

namespace musa::script {

namespace {

void set_bytes(WrenVM* vm, std::size_t bytes) { wrenSetSlotDouble(vm, 0, static_cast<double>(bytes)); }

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
    table.add(true, "Musa", "deviceName", musa_device_name);
    table.add(true, "Musa", "totalVmMemory", musa_total_memory);
    table.add(true, "Musa", "usedVmMemory", musa_used_memory);
    table.add(true, "Musa", "freeVmMemory", musa_free_memory);
}

}
