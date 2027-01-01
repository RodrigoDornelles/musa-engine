#include "bindings.hpp"

#include <cstring>

namespace musa::script {

namespace {

const std::map<std::string, WrenForeignMethodFn, std::less<>>& table() {
    static const std::map<std::string, WrenForeignMethodFn, std::less<>> entries = [] {
        Table t;
        register_vec(t);
        register_engine(t);
        register_random(t);
        register_input(t);
        register_i18n(t);
        register_multiplayer(t);
        register_model(t);
        register_texture(t);
        register_load(t);
        register_scatter(t);
        register_draw(t);
        register_terrain(t);
        register_shader(t);
        register_wind(t);
        register_particles(t);
        register_text(t);
        register_system(t);
        register_canvas(t);
        register_audio(t);
        register_physics(t);
        return std::move(t.entries);
    }();
    return entries;
}

}

WrenForeignMethodFn bind_method(WrenVM*, const char*, const char* class_name, bool is_static, const char* signature) {
    const std::string key = std::string{is_static ? "s:" : "i:"} + class_name + "." + signature;
    const auto found = table().find(key);
    return found == table().end() ? nullptr : found->second;
}

WrenForeignClassMethods bind_class(WrenVM*, const char*, const char* class_name) {
    WrenForeignClassMethods methods{};
    if (std::strncmp(class_name, "Vec", 3) == 0 && class_name[3] >= '2' && class_name[3] <= '4' && class_name[4] == '\0') {
        methods.allocate = vec_allocate;
    }
    return methods;
}

}
