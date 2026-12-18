# SM-T700 battery current on Linux 6.12.118

This external module is for the existing Klimt R10 board description and early init loader. It uses the dedicated class-zero adapter and the MAX17050 at address 0x36. It reads battery presence, capacity and cell voltage, plus instantaneous and average battery current. It never programs the gauge, charger or LED controller.

The [MAX17050 data sheet, pages 37–38](https://www.analog.com/media/en/technical-documentation/data-sheets/max17047-max17050.pdf#page=37) defines the signed current registers. The KLIMT_WIFI vendor reference build uses the 10 mΩ scale for both 0x0a and 0x0b. One count corresponds to 156.25 µA. Positive current flows into the cell. The Android Health interface expects µA. A connected USB cable can coexist with negative battery current while the screen is on.

The driver reports charging or discharging only when both readings agree and both magnitudes exceed 20 mA. This deadband is a diagnostic choice. A transition, small current, read failure, absent battery or gauge reset produces unknown status. Current alone cannot establish adapter type, input current, full charge or USB presence. The driver does not synthesize any of those properties. Battery temperature and health reporting remain outside this module.

## Verification

Run the conversion test from this directory with a host compiler.

```sh
cc -Wall -Wextra -Werror -fsanitize=undefined test_current.c -o /tmp/klimt-test-current
/tmp/klimt-test-current
```

Compile a copy of the module source in a separate directory with the matching configured kernel output and Android NDK r28b LLVM tools on PATH.

```sh
make -C "$KERNEL_OUTPUT" M="$PWD" ARCH=arm LLVM=1 CROSS_COMPILE=arm-linux-gnueabi- modules
llvm-strip --strip-debug klimt_gauge_probe.ko -o klimt-gauge-probe.ko
```

The module is embedded in the board-specific boot archive. This source tree does not contain a flashable image. Verify the exact board, loader, device tree, protected partitions and a matching recovery image before any hardware trial.
