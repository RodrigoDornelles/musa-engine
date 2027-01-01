set(WREN_COMMIT e3fc56376cbea438eb77de3fda9daa376f351a32)
string(SUBSTRING "${WREN_COMMIT}" 0 7 WREN_SHORT)
set(WREN_DIR "${CMAKE_SOURCE_DIR}/vendor/wren-${WREN_SHORT}")
if(NOT EXISTS "${WREN_DIR}/src/vm/wren_vm.c")
    set(WREN_ARCHIVE "${WREN_DIR}.tar.gz")
    file(DOWNLOAD
        "https://github.com/wren-lang/wren/archive/${WREN_COMMIT}.tar.gz"
        "${WREN_ARCHIVE}"
        EXPECTED_HASH SHA256=0adcae8bcbaebdbd2b35b7fbf99ebe75227c1d6eae584edde42abf9bd2b396c2
        SHOW_PROGRESS)
    file(ARCHIVE_EXTRACT INPUT "${WREN_ARCHIVE}" DESTINATION "${CMAKE_SOURCE_DIR}/vendor")
    file(RENAME "${CMAKE_SOURCE_DIR}/vendor/wren-${WREN_COMMIT}" "${WREN_DIR}")
    file(REMOVE "${WREN_ARCHIVE}")
endif()

set(WREN_PATCHED "${MUSA_GENERATED}/wren")
file(GLOB_RECURSE WREN_UPSTREAM CONFIGURE_DEPENDS "${WREN_DIR}/src/*")
file(GLOB WREN_PATCHES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/musa-dev/patchs/wren/*.c" "${CMAKE_SOURCE_DIR}/musa-dev/patchs/float32/*.c")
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
target_compile_options(musa_wren PRIVATE -w -O2 ${MUSA_DETERMINISM} -include "${CMAKE_SOURCE_DIR}/cmake/libraries/musa_wren_math.h")

add_dependencies(musa_wren musa_wren_sources)
target_compile_definitions(musa_wren PUBLIC MUSA_WREN_ARENA)
