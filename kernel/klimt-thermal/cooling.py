"""Host-only SM-T700 smp20 cooling DT build and fixed-slot BOOT repack."""

import argparse
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "klimt-smp"))
import prepare as smp

TREE = "9a0466b94cf0385ddc92feb30d0adc50f22238c8777ab009a1d0120f0e148a7c"
BOOT = "9e6c3c31d6a828001aec00a713e194ff4ad8be5806de7c9e747c9d0434e9c3e4"
BASE_SIZE = 57272


def pad(tree):
    tree += bytes(-len(tree) % 4)
    return tree[:4] + struct.pack(">I", len(tree)) + tree[8:]


def compile_tree(original):
    smp.require(smp.sha(original) == smp.DTB, "requires original smp20 DT")
    source = subprocess.check_output(["dtc", "-I", "dtb", "-O", "dts"], input=original)
    addition = subprocess.check_output(
        [
            "cpp",
            "-nostdinc",
            "-undef",
            "-P",
            "-x",
            "assembler-with-cpp",
            HERE / "cpu-cooling.dtsi",
        ]
    )

    def build(data):
        return subprocess.run(
            ["dtc", "-I", "dts", "-O", "dtb", "-E", "cooling_device_property"],
            input=data,
            check=True,
            capture_output=True,
        )

    baseline = build(source)
    roundtrip = subprocess.check_output(
        ["dtc", "-I", "dtb", "-O", "dts"], input=baseline.stdout
    )
    smp.require(roundtrip == source, "base DT round trip")
    result = build(source + addition)
    smp.require(result.stderr == baseline.stderr, "new DT compiler diagnostics")
    smp.require(smp.sha(result.stdout) == TREE, "unreviewed DT")
    return pad(result.stdout)


def pack(base):
    smp.require(smp.sha(base) == smp.TRIAL, "requires installed smp20 BOOT")
    end = smp.PAGE + smp.SIZE
    outer = base[smp.PAGE : end]
    inner = smp.expand(outer, smp.OUTER)
    tree = compile_tree(inner[-BASE_SIZE:])
    updated = inner[:-BASE_SIZE] + tree
    image = smp.expand(updated, smp.INNER)
    smp.require(smp.sha(image) == smp.IMAGE, "kernel changed")
    compressed = subprocess.check_output(
        ["xz", "--format=lzma", "-9", "-c"], input=updated
    )
    wrapped = smp.replace(outer, smp.OUTER, updated, compressed)
    boot = bytearray(base)
    boot[smp.PAGE : end] = wrapped
    old, new = smp.boot_id(base), smp.boot_id(boot)
    if old.digest() != base[576:596]:
        old.update(bytes(4))
        new.update(bytes(4))
    smp.require(old.digest() == base[576:596], "invalid Android v0 image ID")
    boot[576:596] = new.digest()
    smp.require(len(boot) == len(base) and boot[end:] == base[end:], "trailer or size")
    smp.require(smp.sha(boot) == BOOT, "unexpected thermal20 BOOT")
    return {
        "BOOT.img": bytes(boot),
        "inner-payload.bin": updated,
        "device.dtb": tree,
        "Image": image,
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("boot", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    artifacts = pack(args.boot.read_bytes())
    args.output.mkdir(mode=0o700)
    for name, blob in artifacts.items():
        with (args.output / name).open("xb") as out:
            out.write(blob)
        print(name, smp.sha(blob))
