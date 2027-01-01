include(ExternalProject)
include(ProcessorCount)

ProcessorCount(cores)
math(EXPR half "(${cores} + 1) / 2")
if(half LESS 1)
    set(half 1)
endif()

set(MUSA_DREAMCAST_JOBS "${half}" CACHE STRING "parallel jobs for the dreamcast sdk")
set(MUSA_DREAMCAST_SDK "${CMAKE_SOURCE_DIR}/vendor/dreamcast" CACHE PATH "kallistios and sh-elf install")
set(MUSA_DREAMCAST_GAME "${CMAKE_SOURCE_DIR}/musa-games/strikewave" CACHE PATH "game packed into the romdisk")

set(VENDOR "${CMAKE_SOURCE_DIR}/vendor")
include("${CMAKE_CURRENT_LIST_DIR}/dreamcast-versions.cmake")

set(previous "")
foreach(step toolchain kos mkdcdisc)
    add_custom_target(dreamcast_${step}
        COMMAND "${CMAKE_COMMAND}" "-DSTEP=${step}" "-DSDK=${MUSA_DREAMCAST_SDK}" "-DVENDOR=${VENDOR}"
                "-DJOBS=${MUSA_DREAMCAST_JOBS}" -P "${CMAKE_CURRENT_LIST_DIR}/dreamcast-sdk.cmake"
        USES_TERMINAL VERBATIM)
    if(previous)
        add_dependencies(dreamcast_${step} ${previous})
    endif()
    set(previous dreamcast_${step})
endforeach()

ExternalProject_Add(musa_game
    SOURCE_DIR "${CMAKE_SOURCE_DIR}"
    BINARY_DIR "${CMAKE_BINARY_DIR}/game"
    PREFIX "${CMAKE_BINARY_DIR}/prefix"
    CMAKE_ARGS
        "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_CURRENT_LIST_DIR}/dreamcast-toolchain.cmake"
        "-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}"
        "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=${CMAKE_BINARY_DIR}"
        "-DMUSA_DREAMCAST_SDK=${MUSA_DREAMCAST_SDK}"
        "-DMUSA_DREAMCAST_GAME=${MUSA_DREAMCAST_GAME}"
        "-DDEBUG=${DEBUG}"
    BUILD_ALWAYS TRUE
    BUILD_BYPRODUCTS "${CMAKE_BINARY_DIR}/musa_dreamcast.elf"
    USES_TERMINAL_CONFIGURE TRUE
    USES_TERMINAL_BUILD TRUE
    INSTALL_COMMAND ""
    DEPENDS dreamcast_mkdcdisc)

add_custom_command(
    OUTPUT "${CMAKE_BINARY_DIR}/musa_dreamcast.cdi"
    COMMAND "${MKDCDISC}" -e "${CMAKE_BINARY_DIR}/musa_dreamcast.elf" -o "${CMAKE_BINARY_DIR}/musa_dreamcast.cdi" -n MUSA --allow-overwrite
    DEPENDS "${CMAKE_BINARY_DIR}/musa_dreamcast.elf"
    VERBATIM)
add_custom_target(cdi ALL DEPENDS "${CMAKE_BINARY_DIR}/musa_dreamcast.cdi")
add_dependencies(cdi musa_game)
