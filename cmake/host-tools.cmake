if(DEFINED TARGET)
    set(MUSA_HOST_CXX "${CMAKE_BINARY_DIR}/zig-cxx-host")
elseif(CMAKE_CROSSCOMPILING)
    find_program(MUSA_HOST_CXX NAMES c++ g++ clang++ REQUIRED NO_CMAKE_FIND_ROOT_PATH)
else()
    set(MUSA_HOST_CXX "${CMAKE_CXX_COMPILER}")
endif()

set(MUSA_GENERATED "${CMAKE_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${MUSA_GENERATED}")

function(musa_host_tool NAME)
    set(source "${CMAKE_SOURCE_DIR}/musa-dev/scripts/${NAME}.cpp")
    add_custom_command(
        OUTPUT "${MUSA_GENERATED}/musa-${NAME}"
        COMMAND "${MUSA_HOST_CXX}" -std=c++23 -O2 "${source}" -o "${MUSA_GENERATED}/musa-${NAME}"
        DEPENDS "${source}"
        VERBATIM)
endfunction()

musa_host_tool(xxd)
musa_host_tool(patch)
set(MUSA_XXD "${MUSA_GENERATED}/musa-xxd")

function(musa_embed NAME)
    set(header "${MUSA_GENERATED}/${NAME}.hpp")
    add_custom_command(
        OUTPUT "${header}"
        COMMAND "${MUSA_XXD}" -o "${header}" ${ARGN}
        DEPENDS "${MUSA_XXD}" ${ARGN}
        VERBATIM)
    set(MUSA_EMBEDDED ${MUSA_EMBEDDED} "${header}" PARENT_SCOPE)
endfunction()
