#include "common.hpp"

namespace musa::script {

namespace {

void engine_log(WrenVM* vm) {
    std::string text;
    if (require_text(vm, 1, text) && vm_of(vm).host().log) vm_of(vm).host().log(text);
}

void engine_quit(WrenVM* vm) {
    vm_of(vm).host().quit_requested = true;
}

void engine_module_done(WrenVM* vm) {
    std::string name;
    if (!require_text(vm, 1, name)) return;
    Host& host = vm_of(vm).host();
    std::vector<SetupEntry> rest;
    for (SetupEntry& entry : host.pending_setups) {
        if (entry.module != name) {
            rest.push_back(std::move(entry));
            continue;
        }
        bool known = false;
        for (const SetupEntry& other : host.setups) known = known || (other.module == entry.module && other.class_name == entry.class_name);
        if (!known) host.setups.push_back(std::move(entry));
    }
    host.pending_setups = std::move(rest);
}

}

void register_engine(Table& table) {
        table.add(true, "Engine", "log(_)", engine_log);
        table.add(true, "Engine", "quit()", engine_quit);
        table.add(true, "Engine", "moduleDone_(_)", engine_module_done);
}

}
