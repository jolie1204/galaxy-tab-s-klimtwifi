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
