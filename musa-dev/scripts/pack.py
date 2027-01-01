#!/usr/bin/env python3
import argparse
import pathlib
import struct
import zipfile
import zlib

SECTOR = 2048
PADDING_ID = 0xD935
RATIO_FLOOR = 1 << 20
MAX_RATIO = 200


def padding(offset, name):
    gap = (-(offset + 30 + len(name.encode()))) % SECTOR
    if gap == 0:
        return b""
    if gap < 4:
        gap += SECTOR
    return struct.pack("<HH", PADDING_ID, gap - 4) + bytes(gap - 4)


def compressible(data):
    encoder = zlib.compressobj(9, zlib.DEFLATED, -zlib.MAX_WBITS)
    packed = len(encoder.compress(data)) + len(encoder.flush())
    return packed < len(data) and (len(data) <= RATIO_FLOOR or len(data) // max(packed, 1) <= MAX_RATIO)


def pack(source, target, deflate, align):
    files = sorted(
        path for path in source.rglob("*")
        if path.is_file() and path.resolve() != target.resolve()
        and not any(part.startswith(".") for part in path.relative_to(source).parts)
    )
    with zipfile.ZipFile(target, "w") as archive:
        for path in files:
            name = path.relative_to(source).as_posix()
            data = path.read_bytes()
            info = zipfile.ZipInfo(name)
            info.compress_type = zipfile.ZIP_DEFLATED if deflate and compressible(data) else zipfile.ZIP_STORED
            if align and info.compress_type == zipfile.ZIP_STORED:
                info.extra = padding(archive.fp.tell(), name)
            archive.writestr(info, data, compresslevel=9)
            info.extra = b""


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=pathlib.Path)
    parser.add_argument("target", type=pathlib.Path)
    parser.add_argument("--deflate", action="store_true")
    parser.add_argument("--align", action="store_true")
    args = parser.parse_args()
    if not args.source.is_dir():
        parser.error(f"{args.source} is not a folder")
    pack(args.source, args.target, args.deflate, args.align)


if __name__ == "__main__":
    main()
