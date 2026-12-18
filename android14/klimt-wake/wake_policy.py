"""Offline repair for one SM-T700 R10 display-watchdog services archive."""

import argparse
import hashlib
import io
import struct
import zipfile
import zlib
from pathlib import Path

SOURCE = "0c2c98ce00873cc9395240a4868af70f2243533cb0ffdcf99fef623dac6e70f0"
DEX = "classes2.dex"
# PhoneWindowManager.interceptPowerKeyDown, 006c..007e. When long press
# support is false, go to the torch guard (0076) instead of returning (0095).
POWER = bytes.fromhex(
    "5546cd453806270070101aac04000a06380621005246b445126032061c007020deac54002817"
)
# updateSettings, 00a2..00b1. Keep the home_wake_screen user check at
# 00a8. The physically confirmed HOME bit is missing in base mask 64.
HOME = bytes.fromhex(
    "1a02cbed714063fd2a430a0233320800dd020001380204000132280201525c92ed45"
)


def change_policy(dex):
    for pos, expected, offset, replacement in (
        (0x45A010, POWER, 6, bytes.fromhex("0800")),
        (0x45C914, HOME, 16, bytes.fromhex("13020100")),  # const/16 v2, 1
    ):
        if dex[pos : pos + len(expected)] != expected:
            raise ValueError("unexpected policy at " + hex(pos))
        start = pos + offset
        dex[start : start + len(replacement)] = replacement


def build(original):
    if hashlib.sha256(original).hexdigest() != SOURCE:
        raise ValueError("requires the exact unmodified R10 display-watchdog archive")
    result = bytearray(original)
    with zipfile.ZipFile(io.BytesIO(original)) as z:
        entry = z.getinfo(DEX)
        if entry.compress_type != zipfile.ZIP_STORED or entry.flag_bits:
            raise ValueError("expected a stored DEX with inline CRC")
        local = entry.header_offset
        central = z.start_dir
        for item in z.infolist():
            if item == entry:
                break
            central += 46 + sum(struct.unpack_from("<HHH", original, central + 28))
        if original[central + 46 : central + 46 + len(DEX)] != DEX.encode():
            raise ValueError("wrong central directory record")
        offset = local + 30 + sum(struct.unpack_from("<HH", original, local + 26))
        dex = bytearray(z.read(DEX))
        if original[offset : offset + len(dex)] != dex:
            raise ValueError("wrong local entry")
        change_policy(dex)
        dex[12:32] = hashlib.sha1(dex[32:]).digest()
        struct.pack_into("<I", dex, 8, zlib.adler32(dex[12:]))
        result[offset : offset + len(dex)] = dex
        for pos in (local + 14, central + 16):
            struct.pack_into("<I", result, pos, zlib.crc32(dex))
    with zipfile.ZipFile(io.BytesIO(result)) as updated:
        if (
            len(result) != len(original)
            or updated.testzip()
            or updated.read(DEX) != dex
        ):
            raise ValueError("archive verification failed")
    return bytes(result)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = build(args.original.read_bytes())
    with args.output.open("xb") as out:
        out.write(data)
    print(hashlib.sha256(data).hexdigest(), args.output)
