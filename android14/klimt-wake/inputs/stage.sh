#!/usr/bin/env bash
# Host only. Build in a new private output directory.
set -euo pipefail
umask 077
src=$(cd "$(dirname "$0")" && pwd)
gauge="$src/../../../kernel/klimt-gauge"
out=${1:?new output path}
test "$(cat "$KB/include/config/kernel.release")" = 6.12.118-klimt-adbreturn1
mkdir "$out"
out=$(cd "$out" && pwd)
mkdir "$out/module"
cp "$src"/{Makefile,board.c,touchkey.c,touchkey.h} "$out/module/"
cp "$src"/../accel/{sample.h,klimt_accel.c,klimt_accel.h,accel_protocol.h} "$out/module/"
cp "$gauge/current.h" "$out/module/"
test "$(grep -cFx 'module_platform_driver(gauge_driver);' "$gauge/klimt_gauge_probe.c")" = 1
sed '/^module_platform_driver(gauge_driver);$/d' "$gauge/klimt_gauge_probe.c" >"$out/module/gauge.c"
make -C "$KB" M="$out/module" ARCH=arm LLVM=1 CROSS_COMPILE=arm-linux-gnueabi- W=1 -j4 modules
llvm-strip --strip-debug "$out/module/klimt_gauge_probe.ko" -o "$out/klimt-gauge-probe.ko"
llvm-readelf -p .modinfo "$out/klimt-gauge-probe.ko"
test "$(stat -c %s "$out/klimt-gauge-probe.ko")" -le 65536
