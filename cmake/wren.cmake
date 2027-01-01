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

set(WREN_PATCHED "${MUSA_GENERATED}/wren")
file(GLOB_RECURSE WREN_UPSTREAM CONFIGURE_DEPENDS "${WREN_DIR}/src/*")
file(GLOB WREN_PATCHES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/musa-dev/patchs/wren/*.c")
if(MUSA_WREN_FLOAT32)
    file(GLOB WREN_FLOAT32_PATCHES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/musa-dev/patchs/float32/*.c")
    list(APPEND WREN_PATCHES ${WREN_FLOAT32_PATCHES})
endif()
set(WREN_FILES "")
foreach(upstream IN LISTS WREN_UPSTREAM)
    file(RELATIVE_PATH relative "${WREN_DIR}" "${upstream}")
    list(APPEND WREN_FILES "${WREN_PATCHED}/${relative}")
endforeach()
set(WREN_SOURCES ${WREN_FILES})
list(FILTER WREN_SOURCES INCLUDE REGEX "/src/(vm|optional)/[^/]*\\.c$")
add_custom_command(
    OUTPUT "${MUSA_GENERATED}/wren.stamp"
    BYPRODUCTS ${WREN_FILES}
    COMMAND "${MUSA_GENERATED}/musa-patch" --source "${WREN_DIR}" --output "${WREN_PATCHED}" ${WREN_PATCHES}
    COMMAND "${CMAKE_COMMAND}" -E touch "${MUSA_GENERATED}/wren.stamp"
    DEPENDS "${MUSA_GENERATED}/musa-patch" ${WREN_PATCHES} ${WREN_UPSTREAM}
    VERBATIM)
add_custom_target(musa_wren_sources DEPENDS "${MUSA_GENERATED}/wren.stamp")

add_library(musa_wren STATIC ${WREN_SOURCES})
target_include_directories(musa_wren PUBLIC "${WREN_PATCHED}/src/include" PRIVATE "${WREN_PATCHED}/src/vm" "${WREN_PATCHED}/src/optional")
target_compile_definitions(musa_wren PRIVATE WREN_OPT_META=0 WREN_OPT_RANDOM=0)
target_compile_options(musa_wren PRIVATE -w -O2 ${MUSA_DETERMINISM} -include "${CMAKE_SOURCE_DIR}/cmake/musa_wren_math.h")

add_dependencies(musa_wren musa_wren_sources)
if(MUSA_WREN_FLOAT32)
    target_compile_definitions(musa_wren PUBLIC MUSA_WREN_ARENA)
endif()

function(musa_embed NAME)
    set(header "${MUSA_GENERATED}/${NAME}.hpp")
    add_custom_command(
        OUTPUT "${header}"
        COMMAND "${MUSA_XXD}" -o "${header}" ${ARGN}
        DEPENDS "${MUSA_XXD}" ${ARGN}
        VERBATIM)
    set(MUSA_EMBEDDED ${MUSA_EMBEDDED} "${header}" PARENT_SCOPE)
endfunction()
