#include "musa-engine/infrastructure/opengl/gl.hpp"

#ifndef __EMSCRIPTEN__
#include <dlfcn.h>
#endif

namespace musa::graphics::gl {

namespace {

void (*resolve(GetProc get_proc, const char* name))() {
    if (auto* found = get_proc ? get_proc(name) : nullptr) return found;
#ifndef __EMSCRIPTEN__
    static void* library = nullptr;
    if (auto* found = dlsym(RTLD_DEFAULT, name)) return reinterpret_cast<void (*)()>(found);
    for (const char* candidate : {"libGLESv2.so.2", "libGLESv2.so", "libGL.so.1", "libGL.so"}) {
        if (!library) library = dlopen(candidate, RTLD_LAZY | RTLD_GLOBAL);
    }
    if (library) return reinterpret_cast<void (*)()>(dlsym(library, name));
#endif
    return nullptr;
}

}

bool Functions::load(GetProc get_proc, std::string& missing) {
    bool complete = true;
#define MUSA_GL_LOAD(ret, name, ...)                                                      \
    name = reinterpret_cast<ret (*)(__VA_ARGS__)>(resolve(get_proc, "gl" #name));         \
    if (!name) {                                                                           \
        missing += " gl" #name;                                                            \
        complete = false;                                                                  \
    }
    MUSA_GL_FUNCTIONS(MUSA_GL_LOAD)
#undef MUSA_GL_LOAD
    return complete;
}

}
