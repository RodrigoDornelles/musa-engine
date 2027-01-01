function(vendor_file URL DEST SHA256)
    if(NOT EXISTS "${DEST}")
        file(DOWNLOAD "${URL}" "${DEST}" EXPECTED_HASH SHA256=${SHA256} SHOW_PROGRESS)
    endif()
endfunction()

set(LIBRETRO_DIR "${CMAKE_SOURCE_DIR}/vendor/libretro")
vendor_file(
    "https://raw.githubusercontent.com/libretro/RetroArch/ee3eae34c425a1645b923395854dda7f2543df3/libretro-common/include/libretro.h"
    "${LIBRETRO_DIR}/libretro.h"
    64812c79b2a8d91db08e0277978d6c8716446749401a2572b28c876bfd9487b8)

set(CGLTF_DIR "${CMAKE_SOURCE_DIR}/vendor/cgltf")
vendor_file(
    "https://raw.githubusercontent.com/jkuhlmann/cgltf/v1.14/cgltf.h"
    "${CGLTF_DIR}/cgltf.h"
    19db3bdf85f6aa991a3b9d056641bcb39a2ef11cd5211e7a9f6b6c307d9ebc64)

set(STB_DIR "${CMAKE_SOURCE_DIR}/vendor/stb")
vendor_file(
    "https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799/stb_image.h"
    "${STB_DIR}/stb_image.h"
    dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020)

vendor_file(
    "https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799/stb_truetype.h"
    "${STB_DIR}/stb_truetype.h"
    428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f)

set(NOTO_SANS_DIR "${CMAKE_SOURCE_DIR}/vendor/fonts/noto_sans")
vendor_file(
    "https://raw.githubusercontent.com/gly-engine/archive/e59cd110b9a32f88130ddf85b58f2732e006b853/Noto_Sans/NotoSans-Regular-ASCII.ttf"
    "${NOTO_SANS_DIR}/NotoSans-Regular-ASCII.ttf"
    17e89810565fede55e7496c4d0039d99110631fd200b72fa3c16c7e7d03940ea)

set(MESHOPT_DIR "${CMAKE_SOURCE_DIR}/vendor/meshoptimizer")
set(MESHOPT_URL "https://raw.githubusercontent.com/zeux/meshoptimizer/v0.22")
vendor_file("${MESHOPT_URL}/src/meshoptimizer.h" "${MESHOPT_DIR}/meshoptimizer.h"
    47b02a8a87f5156a1fec891557e6e263e85087f774d80c0fd197c79d41d3b651)
vendor_file("${MESHOPT_URL}/src/allocator.cpp" "${MESHOPT_DIR}/allocator.cpp"
    73f4397c469353c71f9c8dc78d96418c5045502302f606403c464d6ac45804fe)
vendor_file("${MESHOPT_URL}/src/indexgenerator.cpp" "${MESHOPT_DIR}/indexgenerator.cpp"
    987b96315e14530be0809f7eda31c9e643b5aafa90619cc5acdc6721bccb2be3)
vendor_file("${MESHOPT_URL}/src/simplifier.cpp" "${MESHOPT_DIR}/simplifier.cpp"
    05c4cc3606e19f9da8bd40a507f8da33c3b63fa86abbdf6307441936af1b3d7c)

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
