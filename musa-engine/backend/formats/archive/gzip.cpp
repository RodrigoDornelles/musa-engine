#include "musa-engine/backend/formats/archive/gzip.hpp"

#include <climits>

#include "musa-engine/backend/formats/reader.hpp"

#define STBI_NO_STDIO
#include "stb_image.h"

namespace musa::assets {

Result<std::vector<std::uint8_t>> gunzip(std::span<const std::uint8_t> bytes, std::size_t limit) {
    Reader in{bytes};
    if (bytes.size() < 18 || bytes.size() > INT_MAX || in.u8(0) != 0x1f || in.u8(1) != 0x8b || in.u8(2) != 8) return failure("not a gzip file");
    const unsigned flags = in.u8(3);
    std::size_t at = 10;
    if (flags & 4) at += 2u + in.u16(at, false);
    for (unsigned field : {8u, 16u}) {
        if (!(flags & field)) continue;
        while (in.ok && in.u8(at++) != 0) {}
    }
    if (flags & 2) at += 2;
    const std::size_t size = in.u32(bytes.size() - 4, false);
    if (!in.ok || at > bytes.size() - 8) return failure("truncated gzip file");
    if (size == 0 || size > limit) return failure("gzip file is empty or too large");
    std::vector<std::uint8_t> out(size);
    const int written = stbi_zlib_decode_noheader_buffer(reinterpret_cast<char*>(out.data()), static_cast<int>(size),
                                                        reinterpret_cast<const char*>(bytes.data() + at), static_cast<int>(bytes.size() - 8 - at));
    if (written != static_cast<int>(size)) return failure("cannot decompress gzip file");
    return out;
}

}
