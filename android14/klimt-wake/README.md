# SM-T700 wake keys on Android 14

Scope is the single klimtwifi R10 test tablet running Linux 6.12. The kernel advertises a hyphenated `gpio-keys` device. It emits 102 for Home, 116 for Power and 114/115 for the volume keys. The shipped `gpio_keys.kl` has a different filename and assigns Home to 172. EventHub selected Generic.kl, so pressing Home produced MOVE_HOME. The additional product layout leaves the generic and underscore layouts in place.

The installed LineageOS policy checks `config_supportLongPressPowerWhenNonInteractive` even for ordinary Power presses from sleep. With the resolved flag false, short press skipped the wake path. The experimental, code-free product overlay targets klimtwifi. Its host idmap resolved true, but Zygote logged a create-multiple failure, Android reported STATE_NO_IDMAP and the live flag stayed false. Retain it here as a reproducible failed experiment. Do not rely on it to enable wake.

## Device-specific policy repair

The confirmed physical Home button was delivered to policy as HOME after the layout fix. It still did not wake the display. The base Lineage hardware wake mask is 64, with Home absent. The shell overlay lookup returned 65. The screen stayed asleep despite an unset (default enabled) home_wake_screen preference. The mask seen inside system_server was not directly measured.

The offline repair targets only the installed R10 display-watchdog services.jar. This is a read-only bind mount at runtime. The file in the raw SYSTEM image is different. The tool refuses any archive other than the original SHA-256, checks both DEX instruction sequences and creates a new file exclusively. Keep all binaries in private storage.

```sh
R10_SERVICES=/private/services.original.jar python3 -B -m unittest discover -s "$K"
python3 -B "$K/wake_policy.py" /private/services.original.jar /private/services.wake.jar
```

* In PhoneWindowManager.interceptPowerKeyDown the noninteractive branch with long-press support disabled now checks the existing torch exclusion before requesting wake. Interactive presses, consumed events and the enabled long-press path retain their previous handling.
* In updateSettings the Home key is treated as present on this device after the existing user preference check. An explicit disabled preference still disables Home wake. Other mask bits and behaviors are untouched.
* Four instruction bytes change in classes2.dex. DEX signature, checksum and ZIP CRC fields are recomputed. The original 25,056,813-byte length, entry offsets and all other members are preserved, including the original archive's non-zipaligned layout. For a future ROM build port the two policy changes in source and validate the effective overlays again.

## Reproduce the initial overlay experiment on a PC

Use Android SDK build tools, the matching Android 14 host versions of idmap2 and validatekeymaps, and the exact target framework-res.apk. Keep the development keystore and build outputs outside the source tree. Run in a private output directory with K pointing to this directory, FRAMEWORK to the device framework APK, and KEYSTORE to a private development keystore. The signing command prompts for credentials.

```sh
aapt2 compile --dir "$K/res" -o res.zip
aapt2 link -I "$FRAMEWORK" --manifest "$K/AndroidManifest.xml" \
  --no-resource-deduping --no-resource-removal -o unsigned.apk res.zip
zipalign -f 4 unsigned.apk aligned.apk
apksigner sign --ks "$KEYSTORE" --ks-key-alias klimtwake --out KlimtWake.apk aligned.apk
python3 -B "$K/test_verify.py"
python3 -B "$K/verify.py" "$FRAMEWORK" KlimtWake.apk
```

## Device acceptance and recovery

The two target paths are `/system/product/usr/keylayout/gpio-keys.kl` and `/system/product/overlay/KlimtWake.apk`. Both must be absent before a first installation. Verify the model, recovery, full SYSTEM backup with independent readback, protected partitions, existing key layouts and both the on-disk and boot-mounted service archives. Retain the original files. An installation changes the SYSTEM digest expected by previous recovery packages. Revalidate it before subsequent work.

After reboot check Enforcing, completed boot, Wi-Fi, the specific KeyLayoutFile in dumpsys input, the overlay status and the live resource value. An existing static overlay already contained true while the running system reported false. A host idmap or an enabled package is insufficient. Check the physical Power and Home buttons individually from sleep and the corresponding display transitions. Verify ordinary Power also sleeps the display and volume keys remain mapped. ADB WAKEUP is only a display control test. It does not exercise the physical keys.

The authorized trial retains both additions. Preserve a verified PC copy and a separate on-device backup of the active services archive. Only stage a matching replacement in the same directory while Android is offline. Verify bytes, owner, mode and SELinux context before atomic rename and again on readback. Keep BOOT, RECOVERY, OTA and SYSTEM unchanged during this step. Never apply an earlier package against the changed SYSTEM or services archive without revalidating the prerequisites. A failure to wake and a failure to boot require separate diagnosis.

## Double tap during this boot · 2026-12-18

On this SM-T700 the stored double_tap_to_wake preference was 1 but the framework resource was false and PowerManager reported mDoubleTapWakeEnabled=false. The Synaptics s5707 continued to deliver BTN_TOUCH contacts with Android asleep during the virtual lamp run. A PC observer first verified a pair and a successful WAKEUP. The owner then confirmed a second wake with only the on-tablet helper active. The Android wake timestamp changed and the foreground bridge stayed active.

The [temporary helper](tap.c) runs as shell until stopped or rebooted. It validates the model and the exact input device, requests a kernel event mask for contact edges only, and checks power state on short tap pairs. It never injects a touch, dismisses a keyguard, holds a wake lock, records input or installs an automatic startup hook. The timing test covers an isolated touch, short pairs, long presses, rapid bounce and invalid edges. Two quick contacts anywhere can wake the display. A suspended touch controller that delivers no events cannot wake this way. Power impact, extended runtime and behavior in deep suspend are unverified.

Build on the PC with the Android r28 NDK LLVM bin directory in NDK and a private output directory in OUT.

```sh
cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined test_tap.c -o "$OUT/test_tap"
"$OUT/test_tap"
"$NDK/armv7a-linux-androideabi34-clang" -std=gnu11 -O2 -Wall -Wextra -Werror -fPIE -pie tap.c -o "$OUT/tap"
```

On the authorized tablet the executable path is /data/local/tmp/klimt-tap-20261218. The --check flag verifies model, input device and ioctl support without entering the event loop. Before stopping, verify the process executable and PID. Reboot ends the process. A leftover binary has no restart hook.

## Rotation investigation · 2026-12-18

The tablet initially had user rotation locked to portrait. Enabling automatic rotation left the orientation listener enabled with no accelerometer samples or proposed rotation. Using Android's manual rotation test, both MatterBridge and the input viewport switched between 2560×1600 and 1600×2560. The final Android user orientation is free.

Samsung's board-universal5420-sensor.c selects the BMA255 accelerometer at 0x18 on I²C 3, orientation P4. The R10 tree disables that bus. The live bus list lacked both that adapter and its sensor. The installed vendor library advertises the sensor and references accelerometer_sensor, enable and poll_delay. Its advertised name alone does not prove sampling.

[Board candidate](klimt-accel.dtso) is PC only. Run `./check-accel.sh /private/R10.dtb` with dtc, fdtoverlay and fdtget on PATH. The test pins the base, checks bus 3 and compares the complete normalized trees. Only that bus status and the sensor node may differ. No boot image has been changed. R10 lacks CONFIG_BMC150_ACCEL. A driver, sensor power and pin checks, and an Android input path compatible with the vendor HAL are still required. The vendor driver used REL_X/Y/Z plus timestamps. Enabling Linux IIO alone cannot demonstrate Android rotation. Verify actual samples, axis signs in both landscape orientations, sleep current, resume and physical rotation before claiming support.

### One-shot sensor diagnostic · PC only

The [probe](accel/klimt_accel_probe.c) uses an existing unbound I²C client on Samsung Klimt WiFi. It requires bus 3, address 0x18, the exact board node and bosch,bma255. It skips a locked or driver-owned client. Each combined transfer sends one register index followed by a read. There are no sensor configuration writes, address scans, automatic driver aliases, timers or input events. Reading a frame can consume new-data flags. Only a successful sample produces a kernel log line.

[Sample decoding](accel/sample.h) requires chip ID 0xfa, range code 3 (±2 g), and a complete six-byte burst with all three new-data bits set. A stale frame stops the attempt. Identical positions may yield identical fresh values. The signed P4 mapping follows Samsung's bma255.c and sensors_core.c. The fallback for an unexpected range or missing power is to stop and diagnose the hardware separately.

To reproduce on the host, use a new private OUT directory, the prepared ARM R10 kernel build directory in KB and the NDK r28 LLVM bin directory in NDK. From this directory run

```sh
cd accel
cc -std=c11 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=all test_sample.c -o "$OUT/test_sample"
"$OUT/test_sample"
mkdir "$OUT/module"
cp Makefile sample.h klimt_accel_probe.c "$OUT/module/"
PATH="$NDK:$PATH" make -C "$KB" M="$OUT/module" ARCH=arm LLVM=1 CROSS_COMPILE=arm-linux-gnueabi- modules
"$NDK/llvm-readelf" -p .modinfo "$OUT/module/klimt_accel_probe.ko"
```

**Earlier diagnostic trial.** The then-installed tree had no target client. First check the schematic and kernel pin ownership, supply voltages and enable sequence for the accelerometer and pull-ups, and the exact running kernel ABI and module policy. A matching vermagic string alone is insufficient. Any later device trial requires separate approval. Validate stationary gravity on all six faces and suspend/resume current before designing a periodic driver. Check the vendor HAL against accelerometer_sensor, enable, poll_delay in ns, REL_X/Y/Z and the timestamp pair REL_DIAL/REL_MISC before SYN_REPORT. Verify SensorService delivery and both landscape rotations in an app following system orientation.

### Double tap after reboot · future work

The current helper ends on reboot. First verify contact delivery in deep suspend with USB disconnected and compare overnight battery drain with and without detection. If input stops, investigate the controller's gesture wake interrupt and kernel suspend path. If contact delivery continues, design an opt-in, least-privilege system component with an off switch, a single instance and no coordinate collection. Require separate approval before installing or enabling it. Test a cold boot, locked-screen wake without unlock, missed and accidental taps, and disabling across reboot. No startup hook is included here.

## Current SM-T700 input trial · 2026-12-20

See [combined driver](inputs/README.md) and [installation results](../internal-install/README.md#2026-12-20-sm-t700-r10-physical-navigation-and-rotation). The installed driver uses the same wiring with a different compatible string and checks both formats. Recovery reported 09/03 dual mode. The subsequent Android boot reported 09/03 single mode. Preserve this distinction. The earlier accelerometer probe and single-format wiring checks below document prior stages.

## Physical navigation on R10 current17 · 2026-12-20

The running Android input list exposed the touchscreen and gpio-keys only. Recovery previously exposed sec_touchkey. The installed gpio-keys layout already assigns scan 102 to Home. The actual Generic.kl assigns 580 to APP_SWITCH and 158 to BACK. The old sec_touchkey.kl assignment of 254 applies to a different device name. No key layout, wake policy or system image change is needed for the proposed tm2-touchkey name.

The [board fragment](klimt-touchkey.dtso) targets the exact current17 DTB. Samsung board-klimt-input.c uses a dedicated GPIO I²C bus on GPD1(4/5), address 0x20 and GPX0(0) with falling edge. The current SDIO bus uses four data lines. The unused eight-bit group has no active reference. Samsung board-klimt-pmic.c supplies the MCU from LDO30 at 1.9 V. Leave the optional LDO38 LED supply unrequested. Linux still registers an LED class device, so inspect actual illumination separately and avoid LED or firmware commands. The existing image contains I2C_GPIO and KEYBOARD_TM2_TOUCHKEY.

Build on a PC with the R10 dtc and fdtoverlay plus Android host fdtget. Use a fresh private output path. The checker pins both complete binary trees. GPX0 has an existing phandle but no exported label. The two overlay targets GPD1 and LDO30 had no phandles. The reviewed sorted delta adds only two handles, the IRQ pin group and the touchkey bus with its child. The base hash prevents reuse on a tree with different handles.

```sh
python3 -B check-touchkey.py /private/current17/device.dtb /private/new.dtb
python3 -B -m unittest test_nav_events test_verify
```

**PC PASS, device HOLD.** On the PC the appended tree grew 496 bytes. Recompression used 8,149,104 of 8,161,471 bytes. The unpacked kernel, original diagnostic archive, external ramdisk and Samsung trailer with embedded payload were preserved. Three ARM replays with a valid marker, invalid marker and absent initrd tag each handed off the expected image and resolved pin, interrupt, supply and key properties. This checks boot handoff only. No physical controller was emulated.

Before a device trial, confirm owner approval and the exact SM-T700, recovery, BOOT backup, current protected partitions, installed wake repair, battery, bridge stop and recovery path. Check the controller version from the panel in recovery and determine active report format. Samsung's Klimt cypress-touchkey.c uses index 1 for Recents and 2 for Back. The midas-compatible candidate expects the single-key register at zero with release bit 3. Firmware above 0x08 supports a separate dual reporting command. In dual mode 0x02 can mean a Recents release and 0x04 a Back press. Firmware version alone cannot establish the active format. If dual mode is possible and unresolved, hold this binding and use a mode-aware reader first. Avoid any controller update or mode write.

Keep on-screen navigation until real presses and Android actions agree. Check system boot completion, SELinux, Wi-Fi, existing registrations, idle IRQ behavior and I²C errors. Verify the exact EventHub layout for each input device. For each short press feed a bounded numeric getevent stream from only the corresponding gpio-keys or tm2-touchkey node to `python3 -B nav_events.py HOME`, `BACK` or `APP_SWITCH`. Do not capture touchscreen data. The checker requires one complete pair with synchronization, rejects phantom and stuck keys, and performs no input injection or settings changes. Also verify the launcher, prior screen and app overview respectively. Repeat after suspend and resume. Retest Power and Home wake.

The observed bottom window is Trebuchet Taskbar. The resolved framework navigation bar flag is false, Lineage force_show_navbar is 0 and enable_taskbar is unset. Trebuchet defaults to enabled on tablets. Its settings observer restarts the launcher on change. Only after all three physical actions work and the change is authorized, disable the taskbar for the current user and verify the launcher and apps in both orientations. Check that Android has not substituted a software navigation bar. Keep a working route back to the settings.
