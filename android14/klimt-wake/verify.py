"""Check a local SM-T700 wake package against the exact target framework on a PC."""

import argparse
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parent
NAME = "config_supportLongPressPowerWhenNonInteractive"
PACKAGE = "org.meonmesh.klimtwifi.wake"


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def run(*args):
    return subprocess.check_output(args, text=True)


def verify_layout(text):
    keys = {}
    for line in text.splitlines():
        fields = line.partition("#")[0].split()
        if not fields:
            continue
        require(len(fields) >= 3 and fields[0] == "key", "unexpected key syntax")
        code = int(fields[1])
        require(code not in keys, "duplicate scan code")
        keys[code] = fields[2:]
    require(
        keys
        == {
            102: ["HOME", "WAKE"],
            114: ["VOLUME_DOWN"],
            115: ["VOLUME_UP"],
            116: ["POWER", "WAKE"],
        },
        "expected R10 GPIO codes and unchanged volume keys",
    )


def verify_manifest(path):
    root = ET.parse(path).getroot()
    ns = "{http://schemas.android.com/apk/res/android}"
    require(root.get("package") == PACKAGE, "wrong package")
    require(
        [item.tag for item in root] == ["uses-sdk", "overlay", "application"],
        "unexpected components",
    )
    require(
        not list(root.find("application"))
        and root.find("application").attrib == {ns + "hasCode": "false"},
        "code or components",
    )
    overlay = root.find("overlay")
    require(
        overlay.attrib
        == {
            ns + k: v
            for k, v in {
                "targetPackage": "android",
                "isStatic": "true",
                "priority": "95",
                "requiredSystemPropertyName": "ro.product.device",
                "requiredSystemPropertyValue": "klimtwifi",
            }.items()
        },
        "unexpected overlay scope",
    )


def check(framework, apk):
    verify_layout((ROOT / "gpio-keys.kl").read_text())
    verify_manifest(ROOT / "AndroidManifest.xml")
    run("validatekeymaps", ROOT / "gpio-keys.kl")
    run("apksigner", "verify", apk)
    run("zipalign", "-c", "4", apk)
    with ZipFile(apk) as z:
        payload = [
            n
            for n in z.namelist()
            if not re.fullmatch(
                r"META-INF/(?:MANIFEST\.MF|[A-Z0-9_-]{1,8}\.(?:SF|RSA|EC|DSA))", n
            )
        ]
        require(
            sorted(payload) == ["AndroidManifest.xml", "resources.arsc"],
            "overlay must contain only manifest and resources",
        )
    info = run("aapt2", "dump", "badging", apk)
    for expected in (
        f"package: name='{PACKAGE}'",
        "targetPackage='android'",
        "priority='95'",
        "isStatic='true'",
        "targetSdkVersion:'34'",
        "requiredPropertyName='ro.product.device'",
        "requiredPropertyValue='klimtwifi'",
    ):
        require(expected in info, f"bad manifest: {expected}")
    resources = run("aapt2", "dump", "resources", apk)
    require(
        re.findall(r"resource 0x[0-9a-f]+ (\S+)", resources) == ["bool/" + NAME],
        "unexpected overlay resource",
    )
    with tempfile.TemporaryDirectory() as temp:
        mapping = Path(temp) / "wake.idmap"
        run(
            "idmap2",
            "create",
            "--target-apk-path",
            framework,
            "--overlay-apk-path",
            apk,
            "--idmap-path",
            mapping,
            "--policy",
            "public",
            "--policy",
            "product",
        )
        dump = run("idmap2", "dump", "--idmap-path", mapping)
        ids = re.findall(r"^\s*(0x[0-9a-f]+) ->", dump, re.MULTILINE)
        require(
            len(ids) == 1 and f"(bool/{NAME} -> bool/{NAME})" in dump,
            "wrong resource map",
        )
        for config in ("en", "ko-rKR", "en-rUS-sw800dp-land-v34"):
            lookup = run(
                "idmap2",
                "lookup",
                "--idmap-path",
                mapping,
                "--config",
                config,
                "--resid",
                ids[0],
            )
            require(
                lookup.strip().endswith("value=true"), "expected true for " + config
            )
    print(
        "PASS: GPIO layout, restricted APK, signature, alignment and one product resource"
    )
    print("Device overlay lookup and physical presses still required.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("framework", type=Path)
    parser.add_argument("apk", type=Path)
    args = parser.parse_args()
    check(args.framework.resolve(), args.apk.resolve())
