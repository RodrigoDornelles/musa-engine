cmake_minimum_required(VERSION 3.20)

if(DEFINED TARGET)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_SOURCE_DIR}/cmake/zig-toolchain.cmake" CACHE STRING "zig cross compiler")
endif()

project(musa LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(DEBUG "keep symbols and skip size optimizations" OFF)
option(MUSA_TESTS "build the determinism and scripting tests" OFF)

include(cmake/vendor.cmake)

set(MUSA_DETERMINISM -ffp-contract=off -fno-math-errno -fno-fast-math)

add_library(musa_wren STATIC ${WREN_SOURCES})
target_include_directories(musa_wren PUBLIC "${WREN_DIR}/src/include" PRIVATE "${WREN_DIR}/src/vm" "${WREN_DIR}/src/optional")
target_compile_definitions(musa_wren PRIVATE WREN_OPT_META=0 WREN_OPT_RANDOM=0)
target_compile_options(musa_wren PRIVATE -w -O2 ${MUSA_DETERMINISM} -include "${CMAKE_SOURCE_DIR}/cmake/musa_wren_math.h")

add_library(musa_meshopt STATIC "${MESHOPT_DIR}/allocator.cpp" "${MESHOPT_DIR}/indexgenerator.cpp" "${MESHOPT_DIR}/simplifier.cpp")
target_include_directories(musa_meshopt PUBLIC "${MESHOPT_DIR}")
target_compile_options(musa_meshopt PRIVATE -w -O2 -fno-exceptions -fno-rtti ${MUSA_DETERMINISM})

file(GLOB_RECURSE MUSA_ENGINE_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/musa-engine/*.cpp")
set(MUSA_LIBRETRO_SOURCES ${MUSA_ENGINE_SOURCES})
list(FILTER MUSA_ENGINE_SOURCES EXCLUDE REGEX "/musa-engine/frontend/machine/libretro/")
list(FILTER MUSA_LIBRETRO_SOURCES INCLUDE REGEX "/musa-engine/frontend/machine/libretro/")

add_library(musa_engine STATIC ${MUSA_ENGINE_SOURCES})
target_include_directories(musa_engine PUBLIC "${CMAKE_SOURCE_DIR}/include")
target_include_directories(musa_engine SYSTEM PRIVATE "${CGLTF_DIR}" "${STB_DIR}")
find_package(Threads REQUIRED)
target_link_libraries(musa_engine PUBLIC musa_wren Threads::Threads ${CMAKE_DL_LIBS})
target_link_libraries(musa_engine PRIVATE musa_meshopt)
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
target_include_directories(musa_libretro PRIVATE "${CMAKE_SOURCE_DIR}/include")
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
    target_compile_definitions(musa_tests PRIVATE MUSA_GAMES_DIR="${CMAKE_SOURCE_DIR}/musa-games")
    target_compile_options(musa_tests PRIVATE -Wall -Wextra ${MUSA_DETERMINISM})
    enable_testing()
    add_test(NAME musa_tests COMMAND musa_tests)
    add_test(NAME layers COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -P ${CMAKE_SOURCE_DIR}/cmake/check_layers.cmake)
endif()
