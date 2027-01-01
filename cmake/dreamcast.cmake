set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE OFF)

set(MUSA_DETERMINISM -ffp-contract=off -fno-math-errno -fno-fast-math)

add_executable(musa_cube
    musa-engine/common/math/trig.cpp
    musa-engine/backend/assets/library.cpp
    musa-engine/backend/assets/mesh.cpp
    musa-engine/infrastructure/dreamcast/device.cpp
    musa-engine/frontend/machine/dreamcast/main.cpp)
target_include_directories(musa_cube PRIVATE "${CMAKE_SOURCE_DIR}/include")
target_compile_options(musa_cube PRIVATE -Wall -Wextra -fno-exceptions -fno-rtti ${MUSA_DETERMINISM})
