vendor_file(
    "https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799/stb_vorbis.c"
    "${STB_DIR}/stb_vorbis.c"
    97a8febc738e6a29fafc8d8bc557c7f17ad3db7ba6544485f59395cc6008b764)

set(MINIMP3_DIR "${CMAKE_SOURCE_DIR}/vendor/minimp3")
vendor_file(
    "https://raw.githubusercontent.com/lieff/minimp3/928adbca79502dbeb4cd6dc8194c31c36228e221/minimp3.h"
    "${MINIMP3_DIR}/minimp3.h"
    fd0653dd2fc64a508013bf1069259a1d83dd225ebbebc2971295f1249603bd4e)

set(SONIVOX_DIR "${CMAKE_SOURCE_DIR}/vendor/sonivox")
set(SONIVOX_ARCHIVE "${CMAKE_SOURCE_DIR}/vendor/sonivox-4.0.2.tar.gz")
if(NOT EXISTS "${SONIVOX_DIR}/arm-wt-22k/lib_src/eas_public.c")
    file(DOWNLOAD
        "https://github.com/EmbeddedSynth/sonivox/archive/refs/tags/v4.0.2.tar.gz"
        "${SONIVOX_ARCHIVE}"
        EXPECTED_HASH SHA256=5c513d7a6fa0ebf61afd3b96da881e3014edf53acfb8d08a63dd853fca37c1fa
        SHOW_PROGRESS)
    file(ARCHIVE_EXTRACT INPUT "${SONIVOX_ARCHIVE}" DESTINATION "${CMAKE_SOURCE_DIR}/vendor")
    file(REMOVE_RECURSE "${SONIVOX_DIR}")
    file(RENAME "${CMAKE_SOURCE_DIR}/vendor/sonivox-4.0.2" "${SONIVOX_DIR}")
    file(REMOVE "${SONIVOX_ARCHIVE}")
endif()

function(musa_sonivox_config)
    set(PROJECT_VERSION_MAJOR 4)
    set(PROJECT_VERSION_MINOR 0)
    set(PROJECT_VERSION_PATCH 2)
    set(PROJECT_VERSION_TWEAK 0)
    set(NUM_OUTPUT_CHANNELS 2)
    set(MAX_SYNTH_VOICES 64)
    foreach(flag UNIFIED_DEBUG_MESSAGES EAS_WT_SYNTH EAS_FM_SYNTH _FILTER_ENABLED DLS_SYNTHESIZER _REVERB_ENABLED
            _CHORUS_ENABLED _XMF_PARSER _RMID_PARSER _16_BIT_SAMPLES _SAMPLE_RATE_44100 _SF2_SUPPORT _FLOAT_DCF)
        set(${flag} ON)
    endforeach()
    set(out "${CMAKE_BINARY_DIR}/sonivox")
    configure_file("${SONIVOX_DIR}/arm-wt-22k/host_src/eas_options.cmake" "${out}/eas_options.h" @ONLY)
    configure_file("${SONIVOX_DIR}/arm-wt-22k/host_src/eas_version.cmake" "${out}/eas_version.h" @ONLY)
    file(CONFIGURE OUTPUT "${out}/eas_visibility.h" CONTENT "#pragma once\n#define EAS_PUBLIC\n#define EAS_PRIVATE\n")
endfunction()
musa_sonivox_config()

set(SONIVOX_SOURCES host_src/eas_config.c host_src/eas_report.c src/rmidi.c src/hostmm_ng.c)
foreach(name chorus dlssynth flog math mdls midi mixbuf mixer pan pcm public reverb smf tonecontrol voicemgt xmf sndlibmgt
        wtengine wtsynth fmengine fmsynth fmtables fmsndlib sf2 filter_float)
    list(APPEND SONIVOX_SOURCES lib_src/eas_${name}.c)
endforeach()
list(APPEND SONIVOX_SOURCES lib_src/wt_200k_G.c)
list(TRANSFORM SONIVOX_SOURCES PREPEND "${SONIVOX_DIR}/arm-wt-22k/")

add_library(musa_audio STATIC ${SONIVOX_SOURCES} "${STB_DIR}/stb_vorbis.c")
target_include_directories(musa_audio SYSTEM PUBLIC
    "${CMAKE_BINARY_DIR}/sonivox"
    "${SONIVOX_DIR}/arm-wt-22k/host_src"
    "${MINIMP3_DIR}"
    "${STB_DIR}")
target_include_directories(musa_audio SYSTEM PRIVATE "${SONIVOX_DIR}/arm-wt-22k/lib_src" "${SONIVOX_DIR}/fakes")
target_compile_options(musa_audio PRIVATE -w -O2 -fno-strict-aliasing -fwrapv)
target_link_libraries(musa_audio PUBLIC m)
