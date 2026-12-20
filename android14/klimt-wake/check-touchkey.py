"""Build and validate a private SM-T700 R10 DTB copy. No device access."""

import sys
import tempfile
from hashlib import sha256
from pathlib import Path
from subprocess import check_output

BASE = "0546d6a5835c9bb87b793bbe65d6666ad33fd12435527bc4e64d73680251227d"
CANDIDATE = "525ce9734e33076783eb16bfa72bf187deeee00531af96ceb64f70a927d2706a"
PINS = "/soc/pinctrl@13400000"
BUS = "/i2c-touchkey"
KEYS = BUS + "/touchkey@20"


def check(actual, expected):
    if actual != expected:
        raise ValueError(f"expected {expected}, found {actual}")


def validate(tree):
    def prop(node, key, fmt="u"):
        return check_output(["fdtget", "-t", fmt, tree, node, key], text=True).strip()

    def handle(node):
        return prop(node, "phandle")

    gpd1 = handle("/soc/pinctrl@13410000/gpd1-gpio-bank")
    gpx0 = handle(PINS + "/gpx0-gpio-bank")
    vcc = handle("/soc/i2c@12cd0000/pmic@66/regulators/LDO30")
    irq = PINS + "/touchkey-irq-pins"
    check(prop("/soc/mmc@12210000", "bus-width"), "4")
    check(prop(BUS, "compatible", "s"), "i2c-gpio")
    check(prop(BUS, "sda-gpios"), f"{gpd1} 4 6")
    check(prop(BUS, "scl-gpios"), f"{gpd1} 5 6")
    check(prop(BUS, "i2c-gpio,delay-us"), "1")
    check(prop(irq, "samsung,pins", "s"), "gpx0-0")
    check(prop(irq, "samsung,pin-function"), "15")
    check(prop(irq, "samsung,pin-pud"), "3")
    check(prop(KEYS, "compatible", "s"), "cypress,midas-touchkey")
    check(prop(KEYS, "reg"), "32")
    check(prop(KEYS, "interrupt-parent"), gpx0)
    check(prop(KEYS, "interrupts"), "0 2")
    check(prop(KEYS, "vcc-supply"), vcc)
    check(prop(KEYS, "pinctrl-0"), handle(irq))
    check(prop(KEYS, "linux,keycodes"), "580 158")


def build(base, output):
    check(sha256(base.read_bytes()).hexdigest(), BASE)
    source = Path(__file__).with_name("klimt-touchkey.dtso")
    with tempfile.TemporaryDirectory() as tmp:
        overlay = Path(tmp, "nav.dtbo")
        tree = Path(tmp, "nav.dtb")
        # GPX0 is a literal reference into this exact base, absent in the fragment.
        # Verify it against the resolved controller in the merged result below.
        check_output(
            [
                "dtc",
                "-Wno-interrupts_property",
                "-I",
                "dts",
                "-O",
                "dtb",
                "-o",
                overlay,
                source,
            ]
        )
        check_output(["fdtoverlay", "-i", base, "-o", tree, overlay])
        validate(tree)
        # Pin the complete reviewed tree, including every unrelated node.
        data = tree.read_bytes()
        check(sha256(data).hexdigest(), CANDIDATE)
        with output.open("xb") as out:
            out.write(data)
    print("PASS SM-T700 current17 touchkey DTB", CANDIDATE)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: check-touchkey.py CURRENT17.dtb NEW.dtb")
    build(*map(Path, sys.argv[1:]))
