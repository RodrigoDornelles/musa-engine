#include "musa-engine/frontend/dev/script/vm.hpp"

namespace musa::script {

#include "musa_wren.hpp"

std::string_view engine_source() { return {reinterpret_cast<const char*>(musa), musa_size}; }

}
