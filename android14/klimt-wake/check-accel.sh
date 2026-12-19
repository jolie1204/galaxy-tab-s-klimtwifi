#!/usr/bin/env bash
# Host only. Apply the proposed board change to a copy and check its scope.
set -euo pipefail
base="${1:?R10 base DTB required}"
gate=0546d6a5835c9bb87b793bbe65d6666ad33fd12435527bc4e64d73680251227d
test "$(sha256sum "$base" |cut -d' ' -f1)" = "$gate"
out=$(mktemp -d)
trap 'rm -f "$out/overlay" "$out/new" "$out/before" "$out/after"; rmdir "$out"' EXIT
bus=/soc/i2c@12c90000
test "$(fdtget "$base" /aliases i2c3)" = "$bus"
test "$(fdtget "$base" "$bus" status)" = disabled
dtc -@ -I dts -O dtb -o "$out/overlay" "$(dirname "$0")/klimt-accel.dtso"
fdtoverlay -i "$base" -o "$out/new" "$out/overlay"
test "$(fdtget "$out/new" "$bus" status)" = okay
test "$(fdtget "$out/new" "$bus/accelerometer@18" compatible)" = bosch,bma255
test "$(fdtget -t x "$out/new" "$bus/accelerometer@18" reg)" = 18
test "$(fdtget "$out/new" "$bus/accelerometer@18" mount-matrix)" = "-1 0 0 0 1 0 0 0 -1"
dtc -q -q -s -I dtb -O dts "$base" >"$out/before"
dtc -q -q -s -I dtb -O dts "$out/new" >"$out/after"
python3 - "$out" <<'PY'
import pathlib, re, sys
root = pathlib.Path(sys.argv[1])
before, after = [(root / name).read_text() for name in ('before', 'after')]
head, bus = after.split('i2c@12c90000 {')
restored, count = re.subn(r'\n\s*accelerometer@18 \{[^{}]*\};', '', bus)
assert count == 1
assert before == head + 'i2c@12c90000 {' + restored.replace('status = "okay";', 'status = "disabled";', 1)
PY
echo "PASS only the bus 3 status and accelerometer node changed"
