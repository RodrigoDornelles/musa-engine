#include "musa-engine/render/gl.hpp"

namespace musa::render::gl {

bool Functions::load(GetProc get_proc) {
    bool complete = true;
#define MUSA_GL_LOAD(ret, name, ...)                                                      \
    name = reinterpret_cast<ret (*)(__VA_ARGS__)>(get_proc("gl" #name));                  \
    complete = complete && name != nullptr;
    MUSA_GL_FUNCTIONS(MUSA_GL_LOAD)
#undef MUSA_GL_LOAD
    return complete;
}

}
