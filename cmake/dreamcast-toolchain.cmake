cmake_minimum_required(VERSION 3.20)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR sh4)
set(DREAMCAST TRUE)

get_filename_component(DREAMCAST_SDK "${CMAKE_CURRENT_LIST_DIR}/../vendor/dreamcast" ABSOLUTE)
set(KOS_BASE "${DREAMCAST_SDK}/kos")
set(KOS_PORTS "${DREAMCAST_SDK}/kos-ports")

if(NOT EXISTS "${KOS_BASE}/lib/dreamcast/libkallisti.a")
    set(release "gcc15.1.0-kos2.2.1")
    set(archive "${DREAMCAST_SDK}/toolchain.tar.gz")
    message(STATUS "downloading the dreamcast toolchain ${release}")
    file(DOWNLOAD
        "https://github.com/drpaneas/dreamcast-toolchain-builds/releases/download/${release}/dreamcast-toolchain-${release}-linux-x86_64.tar.gz"
        "${archive}"
        EXPECTED_HASH SHA256=5aedadcd82decfd5decccd46a91ecc4e08622921e2a59dbed66d77a2a7ef92bf
        SHOW_PROGRESS)
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${DREAMCAST_SDK}")
    file(REMOVE "${archive}")
endif()

set(CMAKE_C_COMPILER "${DREAMCAST_SDK}/sh-elf/bin/sh-elf-gcc")
set(CMAKE_CXX_COMPILER "${DREAMCAST_SDK}/sh-elf/bin/sh-elf-g++")
set(CMAKE_ASM_COMPILER "${CMAKE_C_COMPILER}")
set(CMAKE_AR "${DREAMCAST_SDK}/sh-elf/bin/sh-elf-gcc-ar" CACHE FILEPATH "")
set(CMAKE_RANLIB "${DREAMCAST_SDK}/sh-elf/bin/sh-elf-gcc-ranlib" CACHE FILEPATH "")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(cpu "-ml -m4-single -matomic-model=soft-imask -ftls-model=local-exec")
set(common "${cpu} -mfsrra -mfsca -ffunction-sections -fdata-sections -fomit-frame-pointer -D_arch_dreamcast -D_arch_sub_pristine -D__DREAMCAST__")
foreach(dir "${KOS_BASE}/include" "${KOS_BASE}/kernel/arch/dreamcast/include" "${KOS_BASE}/addons/include" "${KOS_PORTS}/include")
    string(APPEND common " -isystem ${dir}")
endforeach()
set(CMAKE_C_FLAGS_INIT "${common}")
set(CMAKE_CXX_FLAGS_INIT "${common}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${cpu} -T${KOS_BASE}/utils/ldscripts/shlelf.xc -nodefaultlibs -Wl,--gc-sections -L${KOS_BASE}/lib/dreamcast -L${KOS_BASE}/addons/lib/dreamcast -L${KOS_PORTS}/lib")
set(CMAKE_C_STANDARD_LIBRARIES "-Wl,--start-group -lkallisti -lm -lc -lgcc -Wl,--end-group")
set(CMAKE_CXX_STANDARD_LIBRARIES "-Wl,--start-group -lstdc++ -lkallisti -lm -lc -lgcc -Wl,--end-group")
set(CMAKE_EXECUTABLE_SUFFIX ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_C ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_CXX ".elf")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
