set(ZLIBNG_VERSION 2.2.5)
set(ZLIBNG_DIR "${CMAKE_SOURCE_DIR}/vendor/zlib-ng-${ZLIBNG_VERSION}")
if(NOT EXISTS "${ZLIBNG_DIR}/CMakeLists.txt")
    set(ZLIBNG_ARCHIVE "${ZLIBNG_DIR}.tar.gz")
    file(DOWNLOAD
        "https://github.com/zlib-ng/zlib-ng/archive/refs/tags/${ZLIBNG_VERSION}.tar.gz"
        "${ZLIBNG_ARCHIVE}"
        EXPECTED_HASH SHA256=5b3b022489f3ced82384f06db1e13ba148cbce38c7941e424d6cb414416acd18
        SHOW_PROGRESS)
    file(ARCHIVE_EXTRACT INPUT "${ZLIBNG_ARCHIVE}" DESTINATION "${CMAKE_SOURCE_DIR}/vendor")
    file(REMOVE "${ZLIBNG_ARCHIVE}")
endif()

block()
    set(BUILD_SHARED_LIBS OFF)
    set(ZLIB_COMPAT ON)
    set(ZLIB_ENABLE_TESTS OFF)
    set(ZLIBNG_ENABLE_TESTS OFF)
    set(WITH_GTEST OFF)
    set(WITH_GZFILEOP OFF)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    string(APPEND CMAKE_C_FLAGS " -ffunction-sections -fdata-sections")
    add_subdirectory("${ZLIBNG_DIR}" "${CMAKE_BINARY_DIR}/zlib-ng" EXCLUDE_FROM_ALL)
endblock()
