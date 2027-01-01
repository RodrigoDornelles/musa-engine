set(STB_DIR "${CMAKE_SOURCE_DIR}/vendor/stb")
vendor_file(
    "https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799/stb_image.h"
    "${STB_DIR}/stb_image.h"
    dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020)

vendor_file(
    "https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799/stb_truetype.h"
    "${STB_DIR}/stb_truetype.h"
    428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f)

vendor_file(
    "https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799/stb_vorbis.c"
    "${STB_DIR}/stb_vorbis.c"
    97a8febc738e6a29fafc8d8bc557c7f17ad3db7ba6544485f59395cc6008b764)
