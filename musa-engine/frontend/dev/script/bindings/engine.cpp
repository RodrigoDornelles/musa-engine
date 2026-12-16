#include "common.hpp"

namespace musa::script {

namespace {

void engine_log(WrenVM* vm) {
    std::string text;
    if (require_text(vm, 1, text) && vm_of(vm).host().log) vm_of(vm).host().log(text);
}

}

void register_engine(Table& table) {
        table.add(true, "Engine", "log(_)", engine_log);
}

}
