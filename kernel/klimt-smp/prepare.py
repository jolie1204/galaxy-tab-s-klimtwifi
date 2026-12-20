"""PC-only, fixed-layout SM-T700 nav20 two-CPU trial. No device access."""

import argparse
import gzip
import hashlib
import lzma
import struct
import subprocess
from pathlib import Path

BOOT = "265ca77bb6e61132612f0157d8e904f769245206ad88aeef0be9568334afb0a5"
DTB = "ac0ee702e71a0d564f222fe559d9a155ec0dff14f19170feaf966e7f8c45d926"
CPIO = "6a6b43daef354358df3f9a37bf812dc444996581a0d544073e35cf2f2bbbc346"
IMAGE = "3ee42abf8a6885a33ed92f6ae8f82bef1cc94b0f3d9496e6d7e95320b033b3c8"
TRIAL = "8c1ddbd98e573a825ac1d54a2c10bff9d7024e6c0bd13761cb132d058631f995"
OUTER = (10892, 8172363, lzma.FORMAT_ALONE)
INNER = (39215, 8067043, lzma.FORMAT_XZ)
LIMIT = b"nr_cpus=2 maxcpus=2 "
OLD = b"maxcpus=1 "
PAGE = 2048
SIZE = 8172440


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def expand(data, spec):
    start, end, mode = spec
    decoder = lzma.LZMADecompressor(format=mode)
    result = decoder.decompress(data[start:end])
    require(decoder.eof and not any(decoder.unused_data), "stream or padding")
    require(struct.unpack_from("<I", data, end)[0] == len(result), "size word")
    return result


def replace(data, spec, raw, packed):
    start, end, _ = spec
    require(len(packed) <= end - start, "compressed slot overflow")
    blob = (
        data[:start]
        + packed.ljust(end - start, b"\0")
        + struct.pack("<I", len(raw))
        + data[end + 4 :]
    )
    require(expand(blob, spec) == raw, "round trip")
    return blob


def config(image):
    require(image.count(b"IKCFG_ST") == 1, "embedded config")
    part = image.split(b"IKCFG_ST", 1)[1].split(b"IKCFG_ED", 1)[0]
    return dict(
        line.split(b"=", 1)
        for line in gzip.decompress(part).splitlines()
        if line.startswith(b"CONFIG_")
    )


def check_config(before, after):
    old = before[b"CONFIG_CMDLINE"]
    require(old.startswith(b'"' + OLD), "original command")
    expected = old.replace(OLD, LIMIT, 1)
    require(after[b"CONFIG_CMDLINE"] == expected, "CPU limits")
    require(after[b"CONFIG_CMDLINE_FORCE"] == b"y", "forced command")
    # The host's Rust compiler probe may differ even though Rust is off.
    require(b"CONFIG_RUST" not in after, "unexpected Rust build")
    allowed = {
        b"CONFIG_INITRAMFS_SOURCE",
        b"CONFIG_CMDLINE",
        b"CONFIG_RUSTC_VERSION",
        b"CONFIG_RUSTC_LLVM_VERSION",
        b"CONFIG_RUSTC_HAS_UNNECESSARY_TRANSMUTES",
        b"CONFIG_RUSTC_HAS_SUSPICIOUS_RUNTIME_SYMBOL_DEFINITIONS",
    }
    for key in (before.keys() | after.keys()) - allowed:
        require(before.get(key) == after.get(key), f"config drift {key!r}")
    return expected[1:-1]


def boot_id(boot):
    # Legacy Android boot v0 image ID, including the empty second stage.
    rs = struct.unpack_from("<I", boot, 16)[0]
    pos = PAGE + ((SIZE + PAGE - 1) // PAGE) * PAGE
    h = hashlib.sha1()
    for start, size in ((PAGE, SIZE), (pos, rs), (0, 0)):
        h.update(boot[start : start + size])
        h.update(struct.pack("<I", size))
    return h


def pack(base, new_image, cpio):
    require(sha(base) == BOOT, "wrong nav20 BOOT")
    require(sha(cpio) == CPIO and new_image.count(cpio) == 1, "nav20 initramfs")
    outer = base[PAGE : PAGE + SIZE]
    inner = expand(outer, OUTER)
    require(sha(inner[-57272:]) == DTB, "device tree")
    original = expand(inner, INNER)
    cmd = check_config(config(original), config(new_image))
    require(
        new_image.count(cmd + b"\0") == 2 and OLD not in new_image, "compiled command"
    )
    require(sha(new_image) == IMAGE, "unreviewed Image")
    xz = subprocess.check_output(
        [
            "xz",
            "--check=crc32",
            "--threads=1",
            "--arm",
            "--lzma2=lp=2,lc=2,dict=128MiB,nice=118,mf=bt4,mode=normal",
            "-c",
        ],
        input=new_image,
    )
    updated = replace(inner, INNER, new_image, xz)
    packed = subprocess.check_output(["xz", "--format=lzma", "-9", "-c"], input=updated)
    final = replace(outer, OUTER, updated, packed)
    boot = bytearray(base)
    boot[PAGE : PAGE + SIZE] = final
    old, new = boot_id(base), boot_id(boot)
    if old.digest() != base[576:596]:
        old.update(bytes(4))
        new.update(bytes(4))
    require(old.digest() == base[576:596], "bad base image ID")
    boot[576:596] = new.digest()
    require(
        boot[PAGE + SIZE :] == base[PAGE + SIZE :] and len(boot) == len(base),
        "boot trailer",
    )
    require(sha(boot) == TRIAL, "unexpected trial BOOT")
    return bytes(boot), updated


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("nav20_boot", "image", "cpio", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    args.output.mkdir(mode=0o700)
    image = args.image.read_bytes()
    cpio = args.cpio.read_bytes()
    boot, inner = pack(args.nav20_boot.read_bytes(), image, cpio)
    for name, data in (
        ("Image", image),
        ("BOOT.img", boot),
        ("inner-payload.bin", inner),
        ("device.dtb", inner[-57272:]),
        ("diagnostic.cpio", cpio),
    ):
        with (args.output / name).open("xb") as f:
            f.write(data)
        print(name, sha(data))


if __name__ == "__main__":
    main()
