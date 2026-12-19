# Validation on one Galaxy Tab S SM-T700

## Android 14 Slim, November 18–19, 2026

The inputs and [hardware-tested ZIP checksum](../checksums/hardware-tested-slim.sha256) identify the exact trial. The published retiredtab base build is dated October 7, 2026. Its SYSTEM reported Android 14/API 34, and BOOT used the 3.4.113 Deathly kernel.

| Check | Observed result |
| --- | --- |
| Offline rebuild | Clean `e2fsck -fn` and valid whole-file AOSP test-key signature. The signed ZIP's SYSTEM reconstructed to the verified block image. |
| Footprint | 658,469,922-byte Slim ZIP versus 694,436,055-byte base ZIP. Free ext4 space in SYSTEM increased by 46.5 MiB. |
| TWRP installation | Existing TWRP wrote the expected 394,737 system blocks and reported success. BOOT matched the pre-installation whole-partition hash because the trial started from the identical retiredtab BOOT payload. RECOVERY also retained its pre-installation hash. |
| Same-build upgrade | USERDATA UUID, secure setup settings file and all 45 existing shared file digests matched before first Android boot. |
| Normal boot | Boot completed. The launcher opened, existing setup was retained, and the saved Wi-Fi reconnected with verified internet access. |
| App removal | Android Package Manager confirmed the four target packages were absent. WebView, network stack, keyboard, launcher, Settings, setup and the retained providers were present. |
| Optional Google Play | Google Apps installed after a factory reset. Play Store sign-in completed and the storefront opened. The Play Store installed meonmesh Wemo Controller 4.4.0 (45). The app opened cold in 1,998 ms in a single test. |

The initial unwiped migration from Android 10 did not complete. The existing user-0 data path triggered an SELinux denial during permission migration. A clean Android 14 boot succeeded after factory reset. First setup with Google Apps recorded one `system_server` `OutOfMemoryError` while parceling Package Manager results and a restart. The underlying cause remains unverified. Setup and Play Store download succeeded after the restart.

Wemo LAN discovery and control of a physical load were outside the installation check. Long-run stability, unplugged battery life, other tablet variants and a full-device restore were untested. The [subsequent BOOT-only restore](../kernel/probe.md#android-14-restoration) was verified on this tablet.

On November 19, a fresh host build from the published script passed ext4, ZIP CRC and whole-file signature checks. The BOOT payload, transfer list and updater matched the hardware-tested ZIP. The fresh output SHA-256 was `4f4898ea8334b3d51621aba5661834249a800b8b0c583872a62fff2416544c6c`. The hardware tests above used the earlier archived ZIP.

## Clean setup after the kernel trials

The November 19 TWRP factory reset retained the internal shared files (all regular-file hashes matched) and the unmounted microSD. BOOT and RECOVERY matched their original hashes. The original Android 14 Slim reached the Google welcome screen on Linux 3.4.113. Both setup flags were zero. Play Store and Play services remained installed, with no third-party user apps or accounts. Bluetooth reported ON. The same system_server process was present for over two minutes after boot completion, with no system-process fatal exception or out-of-memory entry in the crash buffer at the final check. Longer-term stability and the earlier restart cause remain unverified.

## Short performance samples before Google Apps

USB connected, screen on and four online cores. Launch times are medians of five runs. Scrolling used 18 repeated swipes on the 60 Hz device.

| Measurement | Base Android 14 | Android 14 Slim |
| --- | ---: | ---: |
| Home CPU busy, 30 seconds after settling | 3.40% | 3.33% |
| Home available memory, median | 1.41 GiB | 1.59 GiB |
| Settings network screen, process-cold | 2.305 s | 2.260 s |
| Settings network screen, process still resident | 0.226 s | 0.287 s |
| Settings frames that missed their deadline | 77/736 (10.5%) | 69/741 (9.3%) |

The idle tests began roughly 24 minutes and 2.5 minutes after boot, respectively. The short measurements showed little speed difference and do not establish what caused the available-memory difference.

## 2026-12-18 PST · SM-T700 R10 display and wake

* Android 14 reported a locked portrait display. After enabling automatic rotation, the orientation listener still had no samples. Manual display and input viewports switched to 2560×1600 and back. MatterBridge 0.8.0 subsequently requested portrait then landscape with Android user rotation still free. The final app viewport was 2560×1600.
* The screen-off Synaptics path produced a pair of contacts. A one-time PC wake was followed by a separate owner-confirmed double tap using only the tablet helper. The power timestamp advanced and the bridge service stayed active. The helper is limited to this boot. Host timing checks, a reproducible ARMv7 build, on-device input mask check, and seven prior policy and key layout checks passed.
* The [accelerometer overlay and host check](../android14/klimt-wake/README.md) passed the matching R10 tree and rejected a nonmatching input. Only bus status and the new sensor node changed in the test output. No boot or system image was installed. Driver and Android sensor delivery remain open. Local evidence is under galaxy-tab-s/evidence/2026-12-18-rotation-touch on the development PC.

## 2026-12-18 PST · SM-T700 R10 accelerometer diagnostic

* PC checks passed for the [one-shot diagnostic](../android14/klimt-wake/README.md#one-shot-sensor-diagnostic--pc-only). ARMv7 compilation, MODPOST and link succeeded against the prepared txwake16 kernel build, reporting 6.12.118-klimt-adbreturn1. The private module SHA-256 was `75f154f57f1cccba07b9769cfee94bd84549e04ed6fc2d5cd9262606921ecdf0`. Evidence is in galaxy-tab-s/evidence/2026-12-18-rotation-touch/accel.6pgbIa.
* Synthetic reads exercised every signed 12-bit value independently on all three axes (12,288 cases) and 11 rejection paths under UBSan. Those cover ID, range, per-axis freshness, short reads and timeouts, including preservation of the output on failure. The pinned overlay comparison, seven prior Python checks and the tap timing test passed again.
* Device stage HOLD. No device access, installation, boot image production or startup changes. Sensor power, physical bus operation, module compatibility, HAL delivery, automatic rotation and deep-suspend wake remain unverified.
