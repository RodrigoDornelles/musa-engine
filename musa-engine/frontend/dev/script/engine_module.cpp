#include "musa-engine/frontend/dev/script/vm.hpp"

#include <string>

namespace musa::script {

#include "musa_wren.hpp"

std::string_view engine_source() {
    static const std::string source = [] {
        std::string text{reinterpret_cast<const char*>(musa), musa_size};
        text.append(reinterpret_cast<const char*>(audio), audio_size);
        text.append(reinterpret_cast<const char*>(random), random_size);
        text.append(reinterpret_cast<const char*>(physics), physics_size);
        text.append(reinterpret_cast<const char*>(canvas), canvas_size);
        return text;
    }();
    return source;
}

}
