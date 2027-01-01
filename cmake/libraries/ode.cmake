set(ODE_COMMIT 0fe716b2aaf2bdfec47c919e44d6713e35cc1729)
string(SUBSTRING "${ODE_COMMIT}" 0 7 ODE_SHORT)
set(ODE_DIR "${CMAKE_SOURCE_DIR}/vendor/ode-${ODE_SHORT}")
if(NOT EXISTS "${ODE_DIR}/ode/src/ode.cpp")
    set(ODE_ARCHIVE "${ODE_DIR}.tar.gz")
    file(DOWNLOAD
        "https://github.com/thomasmarsh/ODE/archive/${ODE_COMMIT}.tar.gz"
        "${ODE_ARCHIVE}"
        EXPECTED_HASH SHA256=7694867e3e351098bd398333988e55dac883f1b425f4f66ed7050b79fa4c3011
        SHOW_PROGRESS)
    file(ARCHIVE_EXTRACT INPUT "${ODE_ARCHIVE}" DESTINATION "${CMAKE_SOURCE_DIR}/vendor")
    file(RENAME "${CMAKE_SOURCE_DIR}/vendor/ODE-${ODE_COMMIT}" "${ODE_DIR}")
    file(REMOVE "${ODE_ARCHIVE}")
endif()

set(MUSA_ODE_GENERATED "${CMAKE_BINARY_DIR}/generated/ode")

set(HAVE_ALLOCA_H 1)
set(HAVE_GETTIMEOFDAY 1)
set(HAVE_INTTYPES_H 1)
set(HAVE_ISNAN 1)
set(HAVE_MALLOC_H 1)
set(HAVE_STDINT_H 1)
set(HAVE_SYS_TIME_H 1)
set(HAVE_SYS_TYPES_H 1)
set(HAVE_UNISTD_H 1)
set(ODE_PRECISION dSINGLE)
set(CCD_PRECISION CCD_SINGLE)

file(READ "${ODE_DIR}/config.h.cmake.in" MUSA_ODE_CONFIG)
file(READ "${CMAKE_SOURCE_DIR}/musa-dev/patchs/ode/almusx_platform.h.in" MUSA_ODE_PLATFORM)
string(REPLACE "#else\n#error \"Need some help identifying the platform!\"" "${MUSA_ODE_PLATFORM}" MUSA_ODE_CONFIG_PATCHED "${MUSA_ODE_CONFIG}")
if(MUSA_ODE_CONFIG_PATCHED STREQUAL MUSA_ODE_CONFIG)
    message(FATAL_ERROR "ode: the platform patch no longer applies to config.h.cmake.in")
endif()
file(CONFIGURE OUTPUT "${MUSA_ODE_GENERATED}/config.h.in" CONTENT "${MUSA_ODE_CONFIG_PATCHED}" @ONLY)
configure_file("${MUSA_ODE_GENERATED}/config.h.in" "${MUSA_ODE_GENERATED}/config.h")
configure_file("${ODE_DIR}/include/ode/precision.h.in" "${MUSA_ODE_GENERATED}/include/ode/precision.h")
configure_file("${ODE_DIR}/include/ode/version.h.in" "${MUSA_ODE_GENERATED}/include/ode/version.h")
configure_file("${ODE_DIR}/libccd/src/ccd/precision.h.in" "${MUSA_ODE_GENERATED}/include/ccd/precision.h")

set(MUSA_ODE_PATCHED "${MUSA_ODE_GENERATED}/patched")
file(GLOB_RECURSE MUSA_ODE_UPSTREAM CONFIGURE_DEPENDS "${ODE_DIR}/ode/src/*")
file(GLOB MUSA_ODE_PATCHES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/musa-dev/patchs/ode/*_patch.cpp")
set(MUSA_ODE_FILES "")
foreach(upstream IN LISTS MUSA_ODE_UPSTREAM)
    file(RELATIVE_PATH relative "${ODE_DIR}/ode" "${upstream}")
    list(APPEND MUSA_ODE_FILES "${MUSA_ODE_PATCHED}/${relative}")
endforeach()
add_custom_command(
    OUTPUT "${MUSA_ODE_GENERATED}/ode.stamp"
    BYPRODUCTS ${MUSA_ODE_FILES}
    COMMAND "${MUSA_GENERATED}/musa-patch" --source "${ODE_DIR}/ode" --output "${MUSA_ODE_PATCHED}" ${MUSA_ODE_PATCHES}
    COMMAND "${CMAKE_COMMAND}" -E touch "${MUSA_ODE_GENERATED}/ode.stamp"
    DEPENDS "${MUSA_GENERATED}/musa-patch" ${MUSA_ODE_PATCHES} ${MUSA_ODE_UPSTREAM}
    VERBATIM)
add_custom_target(musa_ode_sources DEPENDS "${MUSA_ODE_GENERATED}/ode.stamp")

set(MUSA_ODE_SOURCES
    array box capsule collision_cylinder_box collision_cylinder_plane collision_cylinder_sphere collision_kernel
    collision_quadtreespace collision_sapspace collision_space collision_transform collision_trimesh_disabled collision_util
    convex cylinder default_threading error export-dif fastdot fastldltfactor fastldltsolve fastlsolve fastltsolve fastvecscale
    heightfield lcp mass mat matrix memory misc objects obstack ode odeinit odemath plane quickstep ray resource_control
    rotation simple_cooperative sphere step threading_base threading_impl timer util collision_libccd odeou odetls
    joints/amotor joints/ball joints/contact joints/dball joints/dhinge joints/fixed joints/hinge joints/hinge2 joints/joint
    joints/lmotor joints/null joints/piston joints/plane2d joints/pr joints/pu joints/slider joints/transmission joints/universal)
list(TRANSFORM MUSA_ODE_SOURCES PREPEND "${MUSA_ODE_PATCHED}/src/")
list(TRANSFORM MUSA_ODE_SOURCES APPEND ".cpp")

set(MUSA_CCD_SOURCES alloc ccd mpr polytope support vec3)
list(TRANSFORM MUSA_CCD_SOURCES PREPEND "${ODE_DIR}/libccd/src/")
list(TRANSFORM MUSA_CCD_SOURCES APPEND ".c")

set(MUSA_OU_SOURCES atomic customization malloc threadlocalstorage)
list(TRANSFORM MUSA_OU_SOURCES PREPEND "${ODE_DIR}/ou/src/ou/")
list(TRANSFORM MUSA_OU_SOURCES APPEND ".cpp")

add_library(musa_ode STATIC ${MUSA_ODE_SOURCES} ${MUSA_CCD_SOURCES} ${MUSA_OU_SOURCES} "${MUSA_ODE_PATCHED}/src/nextafterf.c"
    "${CMAKE_SOURCE_DIR}/musa-dev/patchs/ode/state.cpp")
set_target_properties(musa_ode PROPERTIES CXX_STANDARD 17)
add_dependencies(musa_ode musa_ode_sources)
target_include_directories(musa_ode SYSTEM PUBLIC "${ODE_DIR}/include" "${MUSA_ODE_GENERATED}/include")
target_include_directories(musa_ode SYSTEM PRIVATE "${MUSA_ODE_GENERATED}" "${MUSA_ODE_PATCHED}/src" "${MUSA_ODE_PATCHED}/src/joints"
    "${ODE_DIR}/libccd/src" "${ODE_DIR}/libccd/src/custom" "${ODE_DIR}/ou/include")
target_include_directories(musa_ode PRIVATE "${CMAKE_SOURCE_DIR}/include")
target_compile_definitions(musa_ode PUBLIC dIDESINGLE
    PRIVATE dOU_ENABLED _OU_NAMESPACE=odeou _OU_FEATURE_SET=_OU_FEATURE_SET_BASICS _OU_TARGET_OS=_OU_TARGET_OS_GENUNIX CCD_IDESINGLE ODE_LIB dNODEBUG dTHREADING_INTF_DISABLED dLIBCCD_ENABLED dLIBCCD_INTERNAL dLIBCCD_CYL_CYL dLIBCCD_CAP_CYL)
target_compile_options(musa_ode PRIVATE -w -O2 -fno-exceptions -fno-rtti ${MUSA_DETERMINISM} -include "${CMAKE_SOURCE_DIR}/cmake/libraries/musa_ode_math.h")
