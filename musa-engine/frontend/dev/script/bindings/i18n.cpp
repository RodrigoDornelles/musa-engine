#include "common.hpp"

namespace musa::script {

namespace {

void set_text(WrenVM* vm, int slot, std::string_view text) { wrenSetSlotBytes(vm, slot, text.data(), text.size()); }

void i18n_load(WrenVM* vm) {
    std::string relative;
    if (!require_text(vm, 1, relative)) return;
    Host& host = vm_of(vm).host();
    auto path = resolve(host, relative);
    if (!path) return fail(vm, path.error());
    host.translations.clear();
    std::error_code error;
    std::filesystem::directory_iterator it{*path, error};
    double count = 0;
    for (; !error && it != std::filesystem::directory_iterator{}; it.increment(error)) {
        const std::filesystem::path file = it->path();
        if (file.extension() != ".po") continue;
        auto text = read_text(file);
        if (!text) return fail(vm, text.error());
        host.translations.add(file.stem().string(), parse_po(*text));
        host.modules.push_back(file);
        ++count;
    }
    wrenSetSlotDouble(vm, 0, count);
}

void i18n_translate(WrenVM* vm) {
    std::string msgid;
    if (require_text(vm, 1, msgid)) set_text(vm, 0, vm_of(vm).host().translations.translate(msgid));
}

void i18n_language(WrenVM* vm) { set_text(vm, 0, vm_of(vm).host().translations.language()); }

void i18n_system_language(WrenVM* vm) { set_text(vm, 0, vm_of(vm).host().translations.system()); }

void i18n_set_language(WrenVM* vm) {
    std::string code;
    if (wrenGetSlotType(vm, 1) != WREN_TYPE_NULL && !require_text(vm, 1, code)) return;
    vm_of(vm).host().translations.force(code);
}

void i18n_languages(WrenVM* vm) {
    const auto codes = vm_of(vm).host().translations.languages();
    wrenEnsureSlots(vm, 2);
    wrenSetSlotNewList(vm, 0);
    for (const std::string& code : codes) {
        set_text(vm, 1, code);
        wrenInsertInList(vm, 0, -1, 1);
    }
}

void i18n_name(WrenVM* vm) {
    std::string code;
    if (!require_text(vm, 1, code)) return;
    const std::string name{vm_of(vm).host().translations.name(code)};
    set_text(vm, 0, name);
}

}

void register_i18n(Table& table) {
    table.add(true, "I18n", "load(_)", i18n_load);
    table.add(true, "I18n", "translate_(_)", i18n_translate);
    table.add(true, "I18n", "language", i18n_language);
    table.add(true, "I18n", "language=(_)", i18n_set_language);
    table.add(true, "I18n", "systemLanguage", i18n_system_language);
    table.add(true, "I18n", "languages", i18n_languages);
    table.add(true, "I18n", "name(_)", i18n_name);
}

}
