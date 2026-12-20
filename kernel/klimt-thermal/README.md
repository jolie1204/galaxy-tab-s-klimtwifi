# SM-T700 CPU cooling on thermal20

The [two-core smp20](../klimt-smp/README.md) boot reached 89 °C with no cooling links on the CPU zones. This device tree connects all four on-chip CPU sensors to the single CPU0/CPU1 frequency policy on this specific 6.12.118 build. Only CPUs 0 and 1 run. See the [device log](../../android14/internal-install/README.md#2026-12-20--thermal20-on-android) for measured results and limits.

## Policy

The existing active trips keep their 10 °C hysteresis. Each trip has a fixed cooling state under the step_wise governor. The strongest active request across the four zones wins. The mapping depends on the exact 12-entry 700–1800 MHz table. A two-second poll supplements interrupts for each CPU zone.

| Trip | Release below | State | Shared maximum |
| --- | --- | --- | --- |
| 85 °C | 75 °C | 6 | 1200 MHz |
| 103 °C | 93 °C | 9 | 900 MHz |
| 110 °C | 100 °C | 11 | 700 MHz |

State 0 allows 1800 MHz. The critical 120 °C trip, GPU zone, voltages, CPU count and kernel binary are unchanged. The caps are engineering choices for this diagnostic tablet. Sustained load and core expansion remain on hold.

## Reproduce on the host

Use Python 3.10+, cpp, xz and the matching kernel dtc (1.7.0-gbcd02b52). Run in this directory with private inputs and a new output path. The script accepts only the exact smp20 BOOT. It checks the decompiled tree round trip, DT compiler diagnostics and pinned tree and image digests. It repacks the compressed payload within its slot and updates the Android v0 ID. It has no signing or device access.

```sh
umask 077
python3 -B cooling.py "$SMP20/BOOT.img" "$NEW_OUTPUT"
KLIMT_THERMAL="$PRIVATE_TRIAL" python3 -B -m unittest discover -v
```

The optional private test expects BOOT-before.img plus the four reference files under thermal20/ in the trial directory. Keep images, backups, packages and raw captures out of Git. Use the existing device gate for any future installation.

## Read-only check after identifying the tablet

Use the verified device serial and ADB server. Start early in normal startup. Leave the workload alone. Do not induce heating or inject temperatures.

```sh
"$ADB" -P "$PORT" -s "$DEVICE_SERIAL" shell "$(cat sample_thermal.sh)" > "$CAPTURE"
python3 -B verify_cooling.py "$CAPTURE"
```

The sampler reads 80 observations roughly one second apart and then checks the links. The verifier requires all 12 bindings, the matching frequency table, both CPUs online and ordered timestamps. A capture with valid links can still show zero throttling. Inspect the counts and any inconsistent limits separately.

The readings are sequential. A state 6 observation at or above 85 °C and a transition from unrestricted at that temperature to state 6 on the next sample within two seconds are reported separately. A later unrestricted sample below 75 °C shows that the limit has cleared by then. These observations cannot determine the precise switching instant, the peak between samples, or long-term behavior.
