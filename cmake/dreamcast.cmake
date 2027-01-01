target_compile_definitions(musa_wren PRIVATE "MUSA_WREN_ARENA_SIZE=(6u<<20)" MUSA_WREN_ARENA_DYNAMIC)
target_compile_options(musa_ode BEFORE PRIVATE "SHELL:-include ${CMAKE_SOURCE_DIR}/cmake/dreamcast_types.h")
target_compile_options(musa_audio PRIVATE "SHELL:-include ${CMAKE_SOURCE_DIR}/cmake/dreamcast_types.h")

target_compile_definitions(musa_engine PRIVATE MUSA_SOUND_DIVISOR=2 MUSA_NO_SYNTH)
target_compile_options(musa_engine PRIVATE -O3)
target_compile_options(musa_wren PRIVATE -O3)

set(MUSA_DREAMCAST_GAME "${CMAKE_SOURCE_DIR}/musa-games/strikewave" CACHE PATH "game packed into the romdisk")
file(GLOB_RECURSE MUSA_DREAMCAST_FILES CONFIGURE_DEPENDS "${MUSA_DREAMCAST_GAME}/*")
set(MUSA_ROMDISK "${MUSA_GENERATED}/romdisk.img")
add_custom_command(
    OUTPUT "${MUSA_ROMDISK}"
    COMMAND "${CMAKE_SOURCE_DIR}/vendor/dreamcast/kos/utils/genromfs/genromfs" -f "${MUSA_ROMDISK}" -d "${MUSA_DREAMCAST_GAME}" -v
    DEPENDS ${MUSA_DREAMCAST_FILES}
    VERBATIM)
set_source_files_properties(musa-engine/frontend/machine/dreamcast/romdisk.S PROPERTIES
    OBJECT_DEPENDS "${MUSA_ROMDISK}"
    COMPILE_DEFINITIONS "MUSA_ROMDISK_PATH=\"${MUSA_ROMDISK}\"")

add_executable(musa_dreamcast
    musa-engine/infrastructure/dreamcast/device.cpp
    musa-engine/infrastructure/dreamcast/libc.cpp
    musa-engine/frontend/machine/dreamcast/main.cpp
    musa-engine/frontend/machine/dreamcast/romdisk.S)
target_link_libraries(musa_dreamcast PRIVATE musa_engine)
target_compile_options(musa_dreamcast PRIVATE -Wall -Wextra -fno-exceptions -fno-rtti ${MUSA_DETERMINISM})
