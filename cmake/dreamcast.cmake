set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE OFF)

add_executable(musa_triangle musa-engine/frontend/machine/dreamcast/main.cpp)
target_compile_options(musa_triangle PRIVATE -Wall -Wextra -fno-exceptions -fno-rtti)
