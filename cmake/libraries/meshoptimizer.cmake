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

add_library(musa_meshopt STATIC "${MESHOPT_DIR}/allocator.cpp" "${MESHOPT_DIR}/indexgenerator.cpp" "${MESHOPT_DIR}/simplifier.cpp")
target_include_directories(musa_meshopt PUBLIC "${MESHOPT_DIR}")
target_compile_options(musa_meshopt PRIVATE -w -O2 -fno-exceptions -fno-rtti ${MUSA_DETERMINISM})
