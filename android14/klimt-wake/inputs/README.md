# SM-T700 R10 navigation and orientation

Use this combination for the measured 09/03 touch controller. The older single-format DTB in the parent directory is a wiring fixture. Recovery identified firmware 0x09, module 0x03, dual flag 1 after the vendor initialization command, and a BMA255 (0xfa) at position 4. Recovery's accelerometer read about 808, 10, 657 counts on the stand. The Android firmware may initialize the touch controller in a different mode.

The touch driver uses the checked GPIO bus, vcc and falling edge IRQ. It reads identity and register 0x1b on probe and resume. A bad transfer, wrong panel or unknown mode fails detection. The four retries are bounded. No LED, firmware or detection-mode writes are issued. The low nibble of a valid report contains a key index and release bit in single mode or two 2-bit fields in dual mode. Code 0x02 means Back down in the first mode and Recents up in the second. The device is named klimt-touchkey and uses the installed Generic.kl codes 580 and 158. Home stays on gpio-keys. The suspend handler releases held keys, suppresses further interrupts and keeps the disable depth balanced across failed resume attempts.

The [BMA255 driver](../accel/klimt_accel.c) binds only the specified Samsung bus 3 client at 0x18. It checks chip ID before programming mode, ±2 g range or bandwidth. The Samsung sensor HAL expects accelerometer_sensor with enable and poll_delay in ns, relative axes with P4 transform and a split boot timestamp. The control files belong to root and group system. The reported acceleration and actual Android display choice both require live verification. Keeping an orientation lock in an app prevents automatic rotation there.

## PC checks

Use the matching ARM kernel output in KB and NDK r28 LLVM tools on PATH alongside dtc, fdtoverlay and fdtget. Use a new private directory for OUT. From this folder run

```sh
bash stage.sh "$OUT"
bash tree.sh "$BASE_DTB" "$OUT"
for src in test_touchkey.c ../accel/test_accel_protocol.c ../accel/test_sample.c ../../../kernel/klimt-gauge/test_current.c
do
    cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all "$src" -o "$OUT/test"
    "$OUT/test"
done
python3 -B -m unittest discover -s .. -p test_nav_events.py
```

stage.sh uses a private copy of the retained gauge code with its registration delegated to board.c. R10 first-stage init loads a single module named klimt_gauge_probe and requires its read-only battery report. Gauge registration remains first. Input driver registration errors are reported separately. A new compilation path can affect the embedded source file string and GNU build ID. Compare the submitted bytes and keep the original artifact.

The private trial embeds the original plain newc archive without its old gauge module, followed by a gzip newc member containing only the replacement module. The matching kernel supports concatenated archives and RD_GZIP. Preserve the original archive span, init bytes, outer ramdisk, boot support payload, wake repair and watchdog. Require PC replay, exact partition checks, owner data checks, and a device-specific backup before any installation. The host scripts here have no deployment or ADB actions.

## Hide the software buttons after physical verification

On this tablet Trebuchet's taskbar and the SystemUI navigation bar are separate windows. The initial taskbar covered a second problem. After all three physical actions were confirmed, setting Lineage System enable_taskbar to 0 restarted the launcher and left a visible NavigationBar0. Even with force_show_navbar set to 0 and config_showNavigationBar resolving false, both DisplayPolicy and CentralSurfacesImpl consult qemu.hw.mainkeys. The common Exynos5420 build requested the software keys with 0. The system server and platform apps have read access to this property. An empty shell getprop was misleading.

The live /system/build.prop is a read-only bind from the verified Panfrost support image. Android 14 init loads /product/etc/build.prop later, allowing the device-specific 1 override. [mainkeys.py](mainkeys.py) pins the original product file and the live bound system file, adds just the one property to a new local file and refuses to overwrite an output. On the PC use a private PROPS folder containing those two originals named product.src and build.live.

```sh
KLIMT_R10_PROPS="$PROPS" python3 -B -m unittest test_mainkeys
python3 -B mainkeys.py "$PROPS/build.live" "$PROPS/product.src" "$PROPS/product.new"
```

A device write requires separate checks for the exact installed files, wake policy, backup, recovery, owner state and physical key behavior. Preserve root ownership, 0644 and system_file context on the product file. The normalized SYSTEM hash changes. Revalidate old update and recovery packages against the actual installed baseline before any future use. Never alter the Panfrost image in place. Confirm the bottom of a real display after restart and inspect both Taskbar and NavigationBar0 windows.
