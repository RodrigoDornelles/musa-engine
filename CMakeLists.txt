cmake_minimum_required(VERSION 3.20)

if(DEFINED TARGET)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_SOURCE_DIR}/cmake/zig-toolchain.cmake" CACHE STRING "zig cross compiler")
endif()

project(musa LANGUAGES C CXX)

if(DREAMCAST)
    include(cmake/dreamcast.cmake)
    return()
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(DEBUG "keep symbols and skip size optimizations" OFF)
option(MUSA_TESTS "build the determinism and scripting tests" OFF)
option(MUSA_WREN_FLOAT32 "4-byte Value and single precision numbers in Wren" OFF)

include(cmake/vendor.cmake)
include(cmake/audio.cmake)

set(MUSA_DETERMINISM -ffp-contract=off -fno-math-errno -fno-fast-math)

add_library(musa_meshopt STATIC "${MESHOPT_DIR}/allocator.cpp" "${MESHOPT_DIR}/indexgenerator.cpp" "${MESHOPT_DIR}/simplifier.cpp")
target_include_directories(musa_meshopt PUBLIC "${MESHOPT_DIR}")
target_compile_options(musa_meshopt PRIVATE -w -O2 -fno-exceptions -fno-rtti ${MUSA_DETERMINISM})

file(GLOB_RECURSE MUSA_ENGINE_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/musa-engine/*.cpp")
set(MUSA_LIBRETRO_SOURCES ${MUSA_ENGINE_SOURCES})
list(FILTER MUSA_ENGINE_SOURCES EXCLUDE REGEX "/musa-engine/(infrastructure|frontend/machine)/")
list(FILTER MUSA_LIBRETRO_SOURCES INCLUDE REGEX "/musa-engine/(infrastructure/(libretro|opengl)|frontend/machine/libretro)/")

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

include(cmake/ode.cmake)

function(musa_embed NAME)
    set(header "${MUSA_GENERATED}/${NAME}.hpp")
    add_custom_command(
        OUTPUT "${header}"
        COMMAND "${MUSA_XXD}" -o "${header}" ${ARGN}
        DEPENDS "${MUSA_XXD}" ${ARGN}
        VERBATIM)
    set(MUSA_EMBEDDED ${MUSA_EMBEDDED} "${header}" PARENT_SCOPE)
endfunction()

file(GLOB MUSA_SHADERS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/musa-assets/shaders/*.glsl")
musa_embed(musa_shaders ${MUSA_SHADERS})
musa_embed(musa_wren "${CMAKE_SOURCE_DIR}/musa-assets/wren/musa.wren" "${CMAKE_SOURCE_DIR}/musa-assets/wren/audio.wren" "${CMAKE_SOURCE_DIR}/musa-assets/wren/random.wren" "${CMAKE_SOURCE_DIR}/musa-assets/wren/physics.wren" "${CMAKE_SOURCE_DIR}/musa-assets/wren/canvas.wren")
musa_embed(musa_fonts "${NOTO_SANS_DIR}/NotoSans-Regular-ASCII.ttf")

add_library(musa_engine STATIC ${MUSA_ENGINE_SOURCES} ${MUSA_EMBEDDED})
target_include_directories(musa_engine PRIVATE "${MUSA_GENERATED}")
target_include_directories(musa_engine PUBLIC "${CMAKE_SOURCE_DIR}/include")
target_include_directories(musa_engine SYSTEM PRIVATE "${CGLTF_DIR}" "${STB_DIR}")
find_package(Threads REQUIRED)
target_link_libraries(musa_engine PUBLIC musa_wren Threads::Threads ${CMAKE_DL_LIBS})
target_link_libraries(musa_engine PRIVATE musa_meshopt musa_audio musa_ode)
target_compile_options(musa_engine PRIVATE
    -Wall -Wextra -Wpedantic -Wno-ignored-attributes
    -fno-exceptions -fno-rtti
    ${MUSA_DETERMINISM})
if(NOT DEBUG)
    target_compile_options(musa_engine PRIVATE -Os -ffunction-sections -fdata-sections)
endif()

if(EMSCRIPTEN)
    add_library(musa_libretro STATIC ${MUSA_LIBRETRO_SOURCES})
else()
    add_library(musa_libretro SHARED ${MUSA_LIBRETRO_SOURCES})
endif()
set_target_properties(musa_libretro PROPERTIES PREFIX "" OUTPUT_NAME "musa_libretro" LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
target_include_directories(musa_libretro PRIVATE "${CMAKE_SOURCE_DIR}/include" "${MUSA_GENERATED}")
target_include_directories(musa_libretro SYSTEM PRIVATE "${LIBRETRO_DIR}")
target_link_libraries(musa_libretro PRIVATE musa_engine m ${CMAKE_DL_LIBS})
target_compile_options(musa_libretro PRIVATE
    -Wall -Wextra -Wpedantic -Wno-ignored-attributes
    -fno-exceptions -fno-rtti
    -fvisibility=hidden -fvisibility-inlines-hidden
    ${MUSA_DETERMINISM})

if(NOT EMSCRIPTEN)
    target_link_options(musa_libretro PRIVATE "-Wl,--version-script=${CMAKE_SOURCE_DIR}/cmake/exports.map")
    if(NOT DEFINED TARGET)
        target_link_options(musa_libretro PRIVATE -static-libstdc++ -static-libgcc)
    endif()
endif()

if(NOT DEBUG)
    target_compile_options(musa_libretro PRIVATE -Os -ffunction-sections -fdata-sections)
    if(NOT EMSCRIPTEN)
        target_link_options(musa_libretro PRIVATE -Wl,--gc-sections -Wl,--build-id=none -s)
    endif()
endif()

if(MUSA_TESTS AND NOT EMSCRIPTEN)
    add_executable(musa_tests tests/main.cpp)
    target_link_libraries(musa_tests PRIVATE musa_engine m)
    if(DEFINED TARGET)
        target_link_options(musa_tests PRIVATE -static)
    endif()
    target_compile_definitions(musa_tests PRIVATE MUSA_GAMES_DIR="${CMAKE_SOURCE_DIR}/musa-games" MUSA_FIXTURES_DIR="${CMAKE_SOURCE_DIR}/tests/fonts")
    target_compile_options(musa_tests PRIVATE -Wall -Wextra ${MUSA_DETERMINISM})
    enable_testing()
    add_test(NAME musa_tests COMMAND musa_tests)
    add_test(NAME layers COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -P ${CMAKE_SOURCE_DIR}/cmake/check_layers.cmake)
endif()
