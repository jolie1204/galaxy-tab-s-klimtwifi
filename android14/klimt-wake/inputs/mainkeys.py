"""Prepare a one-property product override for the measured R10 SM-T700."""

import hashlib
import sys
from pathlib import Path

PRODUCT = "8f4c4f67b4c3feb32cdf403d641b6ccd76fd6663fc96135e104e4f25c51ae608"
SYSTEM = "dc0b9edbd47e7fc73cae8ee929c4dc3d2149cfa006346567d9de6eb39b5d96ba"


def override(system, product):
    if (
        hashlib.sha256(system).hexdigest() != SYSTEM
        or hashlib.sha256(product).hexdigest() != PRODUCT
    ):
        raise ValueError(
            "requires the R10 bound system and original product properties"
        )
    entry = b"qemu.hw.mainkeys=1\n"
    end = b"# end of file\n"
    if (
        b"qemu.hw.mainkeys=0" not in system.splitlines()
        or b"qemu.hw.mainkeys" in product
        or not product.endswith(end)
    ):
        raise ValueError("unexpected navigation setting")
    return product[: -len(end)] + entry + end


if __name__ == "__main__":
    source, product, output = map(Path, sys.argv[1:])
    data = override(source.read_bytes(), product.read_bytes())
    with output.open("xb") as dest:
        dest.write(data)
    print(hashlib.sha256(data).hexdigest())
