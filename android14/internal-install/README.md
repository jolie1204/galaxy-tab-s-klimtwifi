# SM-T700 internal storage installation with Linux 6.12.118

This installer is for the SM-T700 (`klimtwifi`) with TWRP 3.7.0_9-0 and the original Samsung partition layout. It uses the Android 14 LineageOS 21 filesystem and native Exynos display configuration verified in [trial 69](../home-trial/README.md#trial-69). The installer writes BOOT and SYSTEM and leaves the existing ext4 USERDATA partition in place.

## Firmware inputs

- Start with the Linux 6.12.118 Android Home kernel and the corresponding Android 14 filesystem. Keep the verified Exynos device tree, launcher, graphics HAL, panel, composer, Android USB HAL and the quarter-scale screen capture path.
- Apply [the first-stage change](native-storage.patch) to the Home first-stage init and use [the internal mount implementation](mount-trial.h). The init code verifies the exact SYSTEM and USERDATA partition names and coordinates, turns on kernel write protection for SYSTEM, and mounts USERDATA as ext4. The candidate expects unencrypted USERDATA.
- Apply [the Android init changes](persistent-init.patch) to the trial 56 framework rc and include [the Home observer](persistent-home.sh) as `/system/bin/klimt-framework-poll.sh`. This starts from the real profile and calls the normal Android services to observe Home. After 900 seconds, the pre-SELinux watchdog reads the standard Android boot-completed property using the installed policy. It can request TWRP if the framework has not completed startup. The launcher and native frame checks are logged independently and require no persistent receipt.
- Use the stock Linux 6.12.118 SELinux filesystem and printk implementations in place of the trial gates and logging hooks. Apply [the MMC change](mmc-write-support.patch) if starting from the diagnostic MMC overlay. The board-specific kernel arguments retain the single-CPU bring-up configuration, use `androidboot.hardware=universal5420`, and assign serial `SMT700-INSTALL` to ACM for passive boot observation.
- The device candidate keeps Google Play and Play services already in its local filesystem. The four optional preloads removed are ExactCalculator, Eleven, Recorder and Etar. Use your own authorized input images and signing materials.

## Create the installation archive

Provide a full 8,388,608-byte Android boot v0 image with the Samsung trailer and a full 2,527,068,160-byte raw ext4 SYSTEM image. The builder checks both inputs, uses SignApk to sign the full ZIP and then verifies the exact packaged image hashes. The signer executable must support the SignApk command-line syntax, including `-w`.

```sh
python3 android14/internal-install/build_package.py \
  --boot work/boot.img --system work/system.img \
  --signapk work/signapk --cert work/cert.x509.pem --key work/key.pk8 \
  --output work/lineage-21-klimtwifi-linux612.zip
```

Before installing, preserve verified offline partitions, especially BOOT, SYSTEM and USERDATA, outside the tablet. Place the ZIP on an external microSD card and confirm its SHA-256. The installer checks the exact recovery and partition layout and both payload hashes before writing. It verifies SYSTEM after writing and completes the BOOT write last. The backups allow manual recovery if power or USB fails during a write. TWRP and the owner data are outside the installer write set.

## Linux 6.12.118 Wi-Fi station integration

Apply [the SM-T700 SDIO change](brcmfmac-klimt-linear-sdio.patch) to Linux 6.12.118. It selects linear transfers for the `samsung,klimt-wifi` board and adds diagnostics around scan timeout handling. Build ARM modules from the same source, configuration and build environment as the boot kernel. Keep `CONFIG_MODULES=y`, `CONFIG_CFG80211=m`, `CONFIG_BRCMUTIL=m`, `CONFIG_BRCMFMAC=m`, and the SDIO and BCDC options built into the brcmfmac module. Install `cfg80211.ko`, `brcmutil.ko`, `brcmfmac.ko`, and `brcmfmac-wcc.ko` under `/vendor/lib/modules/klimt-wifi` with root ownership and the existing `vendor_file` label. Early init defers SDIO autoprobe while it loads the Broadcom core and the separate WCC provider. It then verifies and binds both BCM4354 SDIO functions before checking for `wlan0`.

For the validated combination, use the authorized SM-T700 OEM `bcmdhd_sta.bin` firmware version 7.26.28.8 and its board `nvram_net.txt` from the existing Android image. Install them as `/vendor/firmware/brcm/brcmfmac4354-sdio.bin` and `/vendor/firmware/brcm/brcmfmac4354-sdio.txt`. Keep the external CLM file with its corresponding generic Linux firmware if reproducing the earlier trial. Install the signed regulatory database pair at the root of `/vendor/firmware`. Give these files the existing `vendor_firmware_file` label.

Use [the Wi-Fi init change](wifi-init.patch) after the existing persistent framework changes. Keep Android's wificond, the Wi-Fi supplicant service and its AIDL declaration. Remove the legacy bcmdhd `android.hardware.wifi@1.0-service.legacy.xml` fragment from the offline SYSTEM image. This selects Android's vendor-Wi-Fi-HAL-free station path.

Install [the connection observer](wifi-status.sh) as `/system/bin/klimt-wifi-status.sh` with mode 0755 and the existing `shell_exec` label. It reports saved-profile association, an IPv4 address and the default route using Android services. It reports either Android's internet validation or a successful gateway probe when available. The script ships without a wireless profile and uses no credentials.

For the Wi-Fi installation candidate, the first-stage watchdog checks Android's boot-completed property after 420 seconds. It requests recovery only if Android has failed that check.

## Physical Wi-Fi station trial on 2026-11-22

With the existing Android 14 SYSTEM and USERDATA, the BOOT-only trial loaded the four modules, bound both BCM4354/1 functions, and registered `wlan0` at 6.620 seconds. The radio used Linux firmware 7.35.349.104 and the board's original NVRAM data. Android completed startup with SELinux enforcing. Its AIDL supplicant reported `COMPLETED` for the requested WPA2 profile, and repeated samples confirmed that association through 399.567 seconds of kernel uptime.

At the end of that trial the Android Wi-Fi agent was still connecting, with only a link-local IPv6 address. The first OEM firmware comparison received a DHCP offer, and the lease timed out while waiting for a DHCP acknowledgment. The board's GPX2 pin 0 out-of-band interrupt registered and delivered interrupts in a separate trial, with scan timeout still present.

The OEM firmware with the linear-transfer module then associated automatically using the saved WPA2 profile. IpClient recorded DHCP DISCOVER, OFFER, REQUEST and ACK. Android reported IPv4 at kernel uptime 182.415 seconds and validated internet connectivity at 186.235 seconds. This run used the profile's automatic MAC mode and an unpinned access point. The software recovery returned to the original TWRP, where full BOOT and RECOVERY readbacks matched.

## Physical internal installation on 2026-11-22

The recovery-signed Wi-Fi installation ZIP SHA-256 is `55c2013b6c70d940aa62ee3eb9e8a95111930305abbeb53add3fe8f06a2c640c`. The archive contains the OEM firmware and the exact board-gated linear-transfer module from the successful trial. Independent host checks covered the raw ext4 filesystem, whole-ZIP CMS signature and all three ARM handoffs. TWRP verified the full SYSTEM and BOOT writes. Recovery readback confirmed both payloads and the original RECOVERY hash. The tablet already had the saved profile on its existing USERDATA.

Installed Linux 6.12.118 mounted internal SYSTEM read-only and the existing ext4 USERDATA writable. Android reached `sys.boot_completed=1` at 123.139 seconds. At 187.073 seconds it was connected to the saved WPA2 profile with IPv4 and a default route. Android validated internet connectivity at 187.400 seconds. The tablet reached these checks automatically after software reboot.

At 214.200 seconds Zygote received SIGKILL. Its one-shot init service left it stopped, and the Wi-Fi supplicant exited at 215.361 seconds. The watchdog at 426.126 seconds read the retained boot-completion property. The surviving USB ACM transport belonged to Linux and only carried logs. The owner subsequently confirmed a black main area with Android navigation or status icons visible.

The retained Android crash record shows `NoSuchElementException` from `Watchdog.addInterestingHidlPids` while collecting diagnostics for a hang. Two earlier watchdog dumps also show the Android UI thread waiting in `RenderProxy::setStopped`. The installation result verified the partition writes and initial Wi-Fi connection. Sustained Android operation and the cause of the rendering stall are open.

The [Watchdog source patch](watchdog-hidl-diagnostics.patch) keeps failed optional HIDL enumeration from interrupting the remaining hang diagnostics. It applies to `frameworks/base`. A temporary BOOT trial used the equivalent catch in the installed `services.jar` while keeping SYSTEM read-only. The framework produced full watchdog diagnostics in the Skia GL trial. A 400×640 capture still had a black central area, and WindowManager reported null current focus. Separate trials with system-process software drawing and with the stock media and Bluetooth service definitions still produced the black area. The Settings launch was accepted, but it did not acquire window focus. The patch addresses the diagnostic crash. The display fix remains open.

A BOOT-only comparison kept the same internal SYSTEM and mounted a fresh RAM profile for Android, after reading the diagnostic files from the existing USERDATA with a read-only mount. WindowManager gave focus to Google setup at 194.367 s. In the same boot, a native 400×640 capture contained visible RGB data at all 92,160 central pixels. WindowManager later reported null current focus at 339.883 s. The second capture contained zero lit pixels in the same region. The clean RAM profile reproduced the black frame. Sustained output on the built-in panel and the cause of the transition remain open.

## Physical installation on 2026-11-21

TWRP 3.7.0_9-0 verified both complete partition writes. The revised BOOT and untouched original RECOVERY were hashed again before boot. Existing USERDATA mounted as writable ext4, while SYSTEM remained read-only. The device reported Android boot completion at kernel uptime 122.727 seconds and later logged the resumed Google setup activity. The owner observed a continuously black internal panel. Treat this build as a diagnostic installation until visible output and input have been verified on the device. The physical device offered only the ACM log transport during this boot. The installed watchdog independently confirmed the boot-completion property after 905.626 seconds of kernel uptime.

The two installed payloads match the local signed r2 archive byte for byte. The ARM bootloader replay passed with valid, invalid and missing ATAG cases. The archive passed detached whole-file CMS verification with the exact AOSP test certificate. The r2 ZIP SHA-256 is `e27831800195875e6245968d27985097cf80f404990d00d5e65e1f50f9fb5edd`. The off-device copies of the original BOOT, SYSTEM and USERDATA were checked against the original device hashes. The backup of USERDATA also passed a read-only ext4 check.

This installation left visible display output, touch, Android ADB, Wi-Fi, Bluetooth and battery reporting open. Keep the original TWRP and verified backups available.


## Direct display check with the stock-calibrated 105-nit setting

On the same SM-T700, raising the fixed S6E3HA1 calibration from the initial 2-nit row to the device's stock 105-nit row produced visibly readable Linux console output. The Android trial reached boot completion at 124.311 seconds. The owner saw the transition to Android and could identify the battery icon and Back triangle. The main Google Welcome area remained black. This verifies physical panel output and some Android system UI. The Home screen, touch input and the main activity's rendered content remain open.

The trial wrote and checked only the BOOT partition. The factory gamma data remains private. The first 105-nit image retained the regular installation watchdog because its build wrapper delegated the non-root stage to the base script. The corrected build checks the exact embedded Android archive and timer marker after linking, and replays the complete boot image before a device write.

## Synaptics registration and scheduled recovery on the SM-T700

The physical Linux 6.12.118 trial detected the Synaptics S5707 at I2C address 0x20 and registered it as an input device. The DTB uses the existing 3.3 V and 1.8 V supplies, GPX1 pin 6 for the interrupt, and GPG1 pin 1 for the active-low reset line. Touch gesture delivery to Android remains unverified. The [board change](synaptics-klimt.dts.patch) applies to the physical Klimt display-trial DTS. The [RMI I2C change](rmi-i2c-reset.patch) applies to Linux 6.12.118. Enable `CONFIG_RMI4_CORE`, `CONFIG_RMI4_I2C`, `CONFIG_RMI4_F11`, and `CONFIG_RMI4_F12`. The trial does not enable RMI4 firmware updates.

The panel identified itself as `42:11:03`, applied the 105-nit calibration and reported DCS power mode `0x9c`. Android reported boot completion at 124.177 seconds and resumed Google Welcome. At 438.041 seconds the trial requested recovery, and TWRP returned with a new boot ID. Full BOOT and original RECOVERY hashes matched again.

This early boot used an inline capture command whose shell variable was expanded by Android init, and the capture service exited before running the shell. The later trial uses a small init hook and an ordinary shell script.

A second boot with the same BOOT hash was observed using an external camera. Android reported boot completion at 123.623 seconds and Google Welcome resumed at 131.249 seconds. The camera showed the navigation triangle and a black main area while Welcome remained active. The second trial also returned to TWRP by software. The new recovery boot ID, matching partition digests and visible recovery menu were verified. The camera evidence and raw console remain private.


## Paired Android capture, external camera and Synaptics trace

Build the timed diagnostic with [the init hook](panel-capture.rc). It launches [the observer](observe-setup.sh) as the Android shell after boot completion. The trial stages the shell file in `/data/local/tmp/klimt-setup-observe.sh`, owned by UID/GID 2000 with mode 0600. The hook restores the Android label. The observer requires the Synaptics S5707 as the input source, counts position and contact events, and records a native frame while Google Welcome is the resumed activity. The diagnostic continues to request TWRP after 420 seconds.

The packed trial kept the previous kernel code, device tree, timings and boot layout. Its unchanged-size CPIO replacement updated only the Android init file. All three ARM handoff replays passed with the updated archive. Host init verification and the shell syntax check passed, and the fixture verified the capture gate and event counter.

At 169.978 seconds the physical SM-T700 saved a verified 400×640 native capture. The matching camera frame showed the same Back triangle and black main area. The native frame's central rectangle was entirely black. Android reported Google Welcome as the focused app, with `mCurrentFocus=null`. Its scoped window and layer dumps yielded no matching Welcome entry at that point. A fresh TWRP boot and both partition digests were verified after the timed return.

The replay with the same BOOT reproduced the black native center while Google Welcome was the focused app and current focus was null. A later WindowManager sample selected a Bluetooth application error dialog. The observations establish that the black area was present in Android's composed frame. The cause inside the app/window path remains open.

The first input sample returned zero position and tracking events. The owner reported a tap without a verified contact timestamp. The longer replay reached init's 155-second service limit and left its final counter empty. The updated observer keeps the input timeout below that service deadline and writes a checkpoint on the first complete position report. These changes passed the host fixture. Physical touch delivery remains unverified. Both runs returned automatically to fresh TWRP with the expected BOOT and original RECOVERY digests.

## Settings and Trebuchet with the existing internal profile

With the verified 105-nit BOOT, the normal Settings intent returned success and the explicit Trebuchet intent was accepted. ActivityTaskManager later reported the real Trebuchet activity resumed. WindowManager still gave focus to the Bluetooth application error dialog and the default HOME intent resolved to LineageOS Setup Wizard. The camera briefly showed an app splash. The later Android capture and simultaneous camera view both showed a black main area.

A longer BOOT-only comparison extended automatic recovery to 710 seconds and woke the display before capture. It sent Back only while WindowManager reported the exact Bluetooth error dialog. The dialog remained focused when sampled, and the fallback Android activity service returned a broken pipe. The Bluetooth preference was preserved. The camera again reached the Trebuchet splash. Zygote exited with SIGKILL at 424.089 seconds and the late native captures failed. The source of that signal is unconfirmed. The native watchdog requested recovery at 728.214 seconds. A new TWRP boot and the full expected BOOT and original RECOVERY digests verified.

## 2026-12-17 · SM-T700 battery current on the installed Android 14 system

The R10 development BOOT replaced only the read-only [MAX17050 gauge module](../../kernel/klimt-gauge/README.md) in the embedded archive. The host checked all 65,536 signed current encodings, replayed three ARM boot paths and verified both the forward and reverse signed packages. The new BOOT SHA-256 is `17a6336857ac6519ae786786816d34189435460c9b84875e792ee721291b7392`. The measured baseline starts with `d2de7f4a`. No firmware or charger configuration was changed by the gauge.

The SM-T700 booted in enforcing mode, reached the boot marker and returned instantaneous and averaged current through Android BatteryProperties. The previous build reported both properties unsupported. The controller reported charging in recovery while the battery gauge reported a negative net current. The display load and boot activity matter when evaluating the PC USB supply. This test does not establish stable USB input voltage or continuous operation under bridge load.

Button brightness was set to zero separately. The Android lights service reported black for the buttons on three awake samples and with the display asleep. The installed kernel did not expose the Samsung touch-key brightness path. Physical LED extinction remains unverified.

The current conversion and direction review included Claude's recommendation to verify the board scale, sign and Android units. During boot and screen activity the fuel gauge showed discharge. After the screen went to sleep, three consecutive average readings were positive. Separate Android property queries returned discharging, unknown during transitions, and charging. Queries sample at different instants. USB presence is still unreported on this Android build, and the visual charging indicator was not verified.

## 2026-12-17 · SM-T700 physical wake keys on R10

This local development trial kept the current17 BOOT. Preflight checked the full 2,527,068,160-byte SYSTEM backup against device readback, the protected partitions, selected owner state and the mounted and on-disk service archives separately. The owner requested retaining the two additions and repairing policy in place. Backups, camera frames and binaries stay outside Git.

The [key layout and policy checks](../klimt-wake/README.md) document the exact scope. Android selected the additional gpio-keys.kl. Physical 102 became HOME(3) and 116 remained POWER(26). Both still failed to wake. The static product overlay passed host validation but the boot log reported idmap creation failure. The live value stayed false even after the package appeared enabled on the next boot.

The second stage changed only the active display-watchdog services archive after comparing independent PC and tablet backups. Seven host tests passed with the exact original. DEX disassembly confirmed the power branch target, torch exclusion and existing Home preference check. Only four instruction bytes and required integrity fields changed. Readback matched SHA-256 `956e741b9663aa5837f78056b386c988939c9a4adb6413ecceea3755537bf0ed`. BOOT, RECOVERY, OTA and selected owner state matched. The system booted Enforcing, accepted its boot marker and obtained IPv4 and IPv6 on Wi-Fi. The bridge stayed stopped.

Injected POWER woke the display, a second POWER put it to sleep and HOME woke it again. PowerManager recorded the power button and wake key reasons respectively. The lock screen timed out after ten seconds. The camera independently showed lit, dark and lit panel states.

The sequence passed twice, including a second start after 274 seconds of screen-off time. No physical Power or Home presses were captured during the post-repair observation window. The two cycles exercised Android input injection. Physical presses, long presses and hardware volume controls still require separate verification. GO to retain the owner-authorized local trial. HOLD wider use.

With the bridge stopped, Wi-Fi later had neither IPv4 nor IPv6 while the display was off and both returned by the end of the second wake cycle. The battery gauge reported negative average current early after boot. Two later averages were positive while instantaneous readings were negative. These readings do not establish sustainable PC USB power or the cause of the network interruption. Keep unattended 24-hour operation on hold.

## 2026-12-20 SM-T700 R10 physical navigation and rotation

Owner authorized this tablet's reboot and input repair. Android initially listed gpio-keys and the touchscreen, with no side controller. Automatic rotation was already enabled, app orientation unspecified and proposed rotation -1. **GO** at 10:47 PST for recovery checks with a stopped bridge, no shared real devices and battery at 99%. The 8 MiB backup matched current17. Recovery verified the Cypress panel 09/03 and dual mode, plus BMA255 chip 0xfa at position 4. See the [input module and checks](../klimt-wake/inputs/README.md).

**GO** at 10:52 PST for this BOOT only, SHA-256 `265ca77bb6e61132612f0157d8e904f769245206ad88aeef0be9568334afb0a5`. The verified forward package hash is `73bf9ab08d4348fed96b56f5e2398de05310eba6fbc11731a4ffbf344a1a6722`. The signed saved image package stayed on the PC. Retained the installation watchdog. The normalized SYSTEM digest starts cbd3b015 and the services repair starts 956e741b. No changes to Android partitions outside BOOT. No app distribution.

PC checks covered 2,048 panel decode combinations plus an invalid mode, P4 axis decoding, register errors and power transitions, 65,536 current codes, identical init, module extraction, detached package signatures and three ARM handoffs. A second build produced the identical device tree. After mapping the source directory, the module differed only in the GNU build ID. At 10:53 PST TWRP verified the installed image. Independent BOOT, RECOVERY, OTA hashes and selected owner state checks passed before reboot. Full images and logs are in private evidence under 2026-12-20-nav/live.

**PASS** at 10:56–10:57 PST for Android 14 boot and actual physical input. The watchdog accepted its marker, SELinux was Enforcing, battery monitoring and Wi-Fi returned, the bridge was stopped and its saved files matched apart from the prior event counter. The panel reported 09/03 single mode in Android. One invalid initial report was discarded at probe. A physical Home pair, two Recents pairs and a Back pair were captured on the dedicated nodes. The owner confirmed all three actions and reported high latency. The existing automatic rotation setting was retained. SensorService had 50 recent BMI055 events. DisplayRotation received approximately (7.70, 0.07, 6.30) m/s² and proposed and selected rotation 1 on the landscape stand. Physical portrait and return require an actual tilt.

**HOLD** for responsiveness. Home reached launcher resume shortly after the event. Android later skipped frames, Settings timed out, and CPU0 accumulated zero idle ticks in a four-second interval. Only CPU0 was online. Retain the earlier multicore safety hold. No CPU configuration change. Disabling Trebuchet enable_taskbar removed Taskbar but exposed the separate NavigationBar0 window. The lower screen still showed three buttons. Keep this observation as a regression check.

### Physical-key preference on nav20

At 11:04 PST **GO** for the authorized SM-T700 hardware navigation repair only. Set one [product override](../klimt-wake/inputs/README.md#hide-the-software-buttons-after-physical-verification) after checking a new exact file backup and the prior SYSTEM baseline. Verified candidate SHA-256 `c5bf3fedc746ba22e7a2e8606b40992b1ddfc4c5b3673cc4b5227e46b0572f91` before and after atomic replacement, including a read-only remount. Retained owner, context, mode, wake files, framework, boot and both protected recovery hashes. Selected USERDATA indicators matched. At 11:05 PST the new normalized SYSTEM was `b23563625390eb57a9aa3aac54a105e088bd31242520621bbd946fdd9226a867`. The earlier signed packages check the previous SYSTEM baseline. Do not use them unchanged. Private evidence is under 2026-12-20-nav/live/hw.

At 11:07–11:08 PST **PASS** for the product override on this tablet. A second boot accepted the watchdog marker, reported Enforcing and registered the two new input devices plus the existing gauge. The panel again dropped one invalid initial report. The product and graphics-bound properties matched the inspected candidates. With QuickstepLauncher focused and awake, neither Taskbar nor NavigationBar0 remained. The bottom display capture showed only the launcher background and apps, with all three previously visible software navigation buttons gone. NetCam showed the upper part of the landscape display only. SensorService was active with fresh data, display rotation and proposal both 1. IPv4 and IPv6 returned. The installed MatterBridge APK and persistent lamp data remained intact, the server was stopped and real device sharing remained disabled.

At 11:08 PST the owner authorized switching off window, transition and animator duration scales. Original global values were 1.0, 1.0 and unset. All three read back as 0. This changes animation timing across the tablet. It does not change CPU topology or establish a latency improvement. Evidence includes live/nav1.png, final-bottom.png, hw/boot.log, hw/info.log, hw/final.log, hw/animation-original.txt and hw/scales.log.

At 11:10–11:12 PST a software Recents and Home trial ended on the launcher. Android logged the Home activity start at 19:10:43.595 UTC and launcher resume at 19:10:46.362 UTC. The 2.77 s interval covers those two log entries only. Recents visibility and physical press-to-display timing were not established. CPU0 was still the only active core and regained idle time during sleep. The display stayed in landscape through the observation. **HOLD** for a physical portrait and return test, post-change physical input speed and any changes to CPU startup. The previous temporary double-tap helper ended on reboot. Two product override regression tests and Ruff passed. Dedicated ADB closed and original USB permissions verified. See live/hw/quick.log, perf-summary.log, last-check.log and live/hwkeys.log.

### 2026-12-20 · Two-core SM-T700 preparation

At 11:37–11:43 PST **GO** for [PC preparation](../../kernel/klimt-smp/README.md) only. **HOLD** for device installation and CPU hotplug. The running Android 14 nav20 tablet still reported only CPU0 online, with eight present and possible. The new 6.12.118 Image was built from the retained kernel sources with both possible and boot CPU counts capped at two. Initramfs and DTB matched nav20 exactly. Initial packing and a second fixed-input repack yielded the same 8 MiB BOOT. ARM decompression and handoff passed 3/3. Host execution of the kernel CPU mapping code over the three returned trees selected 0 and 1 in all three, with one expected DT count warning each. All six controls with a missing hard cap or changed CPU order failed the acceptance check. Five packer tests including the exact private artifact and Ruff passed.

The private AOSP test-key packages use normalized SYSTEM b2356362 and the current wake framework. Whole-file signatures and payload checks passed for both. Trial BOOT SHA-256 `8c1ddbd98e573a825ac1d54a2c10bff9d7024e6c0bd13761cb132d058631f995`, trial ZIP `70445ca70283ce84a803db027b786628803568506acc0ac94833ef6cf07260d9`, nav20 rescue ZIP `6542f0d7b0068ebc9000377f7b3df81f2826f80d7024f24dc184cb849b215325`. The rescue package accepts only the matching intact trial or original nav20 BOOT. An interrupted write with a different digest needs separate assessment. Evidence is private under 2026-12-20-nav/cpu, including map.log, tests.log, repeat.log and the two package folders.

No tablet write, reboot, CPU change or Wemo operation. The original nav20 BOOT remains active. Final readback found 98% battery, IPv4 and IPv6, and no running MatterBridge service. Dedicated ADB closed and USB permissions matched. Independent physical reset to TWRP, actual CPU1 start, thermal stability and latency improvement remain unverified. No store stage.

### 2026-12-20 · Physical recovery check on nav20

At 12:01–12:05 PST **PASS** for physical entry from the working nav20 baseline. The owner reached TWRP from Android using the hardware buttons without a host reboot command. The same SM-T700 reconnected on the same USB port with a different boot ID. TWRP 3.7.0_9-0 reported 100% battery. Its 3.4.39 kernel had four cores online. That observation applies only to recovery. The PC backup read from BOOT matched the original nav20 and the rescue package payload exactly. RECOVERY, OTA, normalized SYSTEM b2356362, boot support and wake framework hashes matched. All nine lamp files were present and matched the backup apart from the permitted event counter. No Wemo action or CPU change. Evidence is private under 2026-12-20-nav/cpu/physical.

This proves a manual path from working Android to original recovery. A real pre-userspace hang has not been induced. Keep the owner available and require authorization for the CPU1 BOOT trial. TWRP must remain untouched. The userspace watchdog alone cannot cover a hang before Linux mounts the initial filesystem.

### 2026-12-20 · smp20 on Android

At 12:11–12:13 PST **GO** for the owner's approved SM-T700 BOOT-only trial. TWRP was still on the physical recovery boot, battery 100%. Rechecked identity, original BOOT and rescue, both package digests and signing records, normalized SYSTEM, support, framework, owner and lamp records. Installed the signed smp20 ZIP 70445ca7 once. The complete BOOT readback matched `8c1ddbd98e573a825ac1d54a2c10bff9d7024e6c0bd13761cb132d058631f995`. RECOVERY, OTA and nine lamp files matched their immediate pre-write values. Reboot requested at 12:13:29. No automatic reversal.

**PASS** for two-core startup and short Android verification. The physical serial console captured nr_cpus=2 maxcpus=2, MPIDRs 80000000 and 80000001 and two active processors at 0.192 s. One expected third-node cap warning. Firmware IBE warning for Spectre v2 on both cores, previously observed on CPU0. No firmware change. The watchdog accepted the marker at uptime 104.902 s. Android reported completed boot, Enforcing, masks 0–1, both launcher and system_server allowed 0–1, Wi-Fi IPv4 and IPv6. Four short windows showed work and local interrupts advancing on each core, including after screen wake. The first provisional checker selected the unused MCT comparator and incorrectly reported a stalled timer. [Local IRQ verification](../../kernel/klimt-smp/README.md#check-a-running-system) passed on all four captures. Nine tests and lint passed.

The launcher crop had no software navigation keys. Hardware input devices and BMA255 registered, with one initial invalid panel report discarded as before. Automatic rotation was on with matching landscape proposal and display. Three injected Recents and Home sequences ended on the launcher. HOME start to launcher resume log gaps were 903, 18 and 39 ms. The old 2.77 s gap was one sample. These intervals do not measure display completion or establish physical key latency. No physical key pair or portrait transition was captured in the bounded post-boot observation. MatterBridge 0.13.0(19) remained stopped, saved data matched apart from the previously permitted event counter. No Wemo operation.

**HOLD** for sustained load or additional cores. During startup a CPU thermal zone read 89 °C. The first active threshold is 85 °C. The installed DT has no CPU cooling maps, no zone-to-cooling-device links were seen and sampled CPU cooling state stayed at zero. Frequency later varied from 800 to 1800 MHz. Check the bindings and demonstrate cooling response before extended load. Initial periodic sampling hit the host timeout after 12 samples. A second bounded five-sample series completed. At 12:20 PST the battery gauge read 98%, 4158 mV and average current −218437 µA in one screen-off sample. Long-term power remains unverified. At uptime 422 s the display was asleep, CPUs 0–1 were online and CPU zones were 49–56 °C. Dedicated ADB closed, USB ACL verified.

Private evidence under 2026-12-20-nav/cpu/physical includes gate.txt, install.log, BOOT-readback.img, console.txt, kernel-first, track.log, checked, stats1–4, thermal1, trend, late-trend, hwkeys.log, cpu-bottom.png, events2, mb-final.log, power-final and final-live. The authorized two-core BOOT remains installed. Do not apply earlier update packages against an unmatched baseline.
