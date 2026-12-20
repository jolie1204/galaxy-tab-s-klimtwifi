#!/usr/bin/env bash
# Produce only the combined DTB in an existing private build directory.
set -euo pipefail
umask 077
src=$(cd "$(dirname "$0")"/.. && pwd)
base=${1:?current17 DTB}
out=${2:?output directory}
test -d "$out" && test ! -e "$out/device.dtb" && test ! -L "$out/device.dtb" || exit 1
scratch=$(mktemp -d)
trap 'rm -f "$scratch"/{base-touch.dtb,panel.dtso,panel.dtbo,accel.dtbo,merged.dtb}; rmdir "$scratch"' EXIT
python3 -B "$src/check-touchkey.py" "$base" "$scratch/base-touch.dtb"
# Keep the checked wiring, select the 09/03 driver with format detection.
sed 's/cypress,midas-touchkey/samsung,klimt-touchkey/' "$src/klimt-touchkey.dtso" > "$scratch/panel.dtso"
dtc -Wno-interrupts_property -I dts -O dtb -o "$scratch/panel.dtbo" "$scratch/panel.dtso"
dtc -I dts -O dtb -o "$scratch/accel.dtbo" "$src/klimt-accel.dtso"
fdtoverlay -i "$base" -o "$scratch/merged.dtb" "$scratch/panel.dtbo" "$scratch/accel.dtbo"
test "$(fdtget "$scratch/merged.dtb" /i2c-touchkey/touchkey@20 compatible)" = samsung,klimt-touchkey
test "$(fdtget "$scratch/merged.dtb" /soc/i2c@12c90000 status)" = okay
test "$(fdtget "$scratch/merged.dtb" /soc/i2c@12c90000/accelerometer@18 compatible)" = bosch,bma255
python3 - "$scratch/merged.dtb" "$out/device.dtb" <<'PY'
from hashlib import sha256
from pathlib import Path
import struct
import sys

data = Path(sys.argv[1]).read_bytes()
data += bytes(-len(data) % 4)
data = data[:4] + struct.pack(">I", len(data)) + data[8:]
if sha256(data).hexdigest() != "ac0ee702e71a0d564f222fe559d9a155ec0dff14f19170feaf966e7f8c45d926":
    raise ValueError("unreviewed combined tree")
with Path(sys.argv[2]).open("xb") as f:
    f.write(data)
PY
