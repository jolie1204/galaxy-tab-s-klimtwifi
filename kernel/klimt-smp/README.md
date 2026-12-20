# SM-T700 nav20 CPU1 diagnostic

**PC only. Device trial on hold.** The SM-T700 uses the 6.12.118 R10 kernel with a forced command line. The single-CPU cap dates to the [USB ACM probe](../probe.md). On the physical nav20 boot Android reports CPU0 online, CPUs 0–7 present and both CPU0 and CPU1 mapped to their respective device-tree nodes. The boot core is a Cortex-A15. One short screen-off sample had 451 idle ticks over 503 ticks, unlike the zero idle ticks seen in short windows after boot. There is no measured speedup yet.

## Build and check

The private build retained the txwake16 kernel sources, ARM LLVM 19.0.1, build number 69 and the installed nav20 diagnostic CPIO. In the matching configuration, use that archive as CONFIG_INITRAMFS_SOURCE and replace the leading `maxcpus=1` with `nr_cpus=2 maxcpus=2` in CONFIG_CMDLINE. Keep CONFIG_CMDLINE_FORCE. Run olddefconfig and build Image in a separate output directory. The original BOOT header is preserved. The effective command comes from the compiled kernel. A header-only edit would leave the diagnostic cap in effect.

[prepare.py](prepare.py) repacks only the reviewed private inputs and checks the resulting BOOT against the tested artifact. Changing build paths can change the embedded kernel configuration and the Image digest. A different build requires fresh review. The tool checks both compression slots and size words, the embedded configuration, CPIO and device tree, the original image ID and the retained outer ramdisk and trailer. It contains no device writes or signing material.

```sh
python3 -B prepare.py "$NAV20/BOOT.img" "$BUILD/arch/arm/boot/Image" "$NAV20/diagnostic.cpio" "$NEW_TRIAL"
KLIMT_SMP_TRIAL="$NEW_TRIAL" python3 -B -m unittest discover -v
```

## What the CPU cap does

The 6.12.118 ARM setup parses the early arguments before arm_dt_init_cpu_maps. With the observed boot MPIDR 0 and this precise DT order, the two possible IDs are 0 and 1. The next node is 0x100 on the other cluster. The host replay of the kernel mapping functions encountered the expected DT count WARN at that node. Reject any different mapping or unexpected warning. The possible CPU limit matters because maxcpus alone leaves the other cores possible. No changes to CCI, clock, voltage, reset or secondary wake protocol are included.

The board DT disables CCI. exynos_mcpm_init therefore cannot complete its CCI probe. The generic Exynos path uses nonsecure SRAM and a wakeup IPI here. The older Samsung implementation used dsb_sev. A mapped core does not prove that the PMU, wakeup, timer interrupts or coherency will work. A timeout or a late secondary start needs the retained console and a new assessment.

## Hardware gate

1. On the working baseline verify a physical reset and entry into original TWRP independently of the running Linux kernel, with the owner available. Confirm the expected recovery identity, protected partitions, power, current BOOT, normalized SYSTEM, support files and owner data. Keep the verified nav20 rescue package accessible on the PC. Android recovery commands alone do not demonstrate physical recovery from an early hang.
2. Keep CPU changes on hold until that route is proven and the specific trial is authorized. The userspace watchdog starts after SMP. Do not try sysfs hotplug as a substitute. No automatic boot reversal is configured.
3. For a future trial preserve early console evidence and require the matching command line, only CPUs 0 and 1 possible, present and online, two advancing per-CPU counters, timer interrupts and clean boot completion. Check SELinux, power and temperature monitoring, Wi-Fi and unchanged MatterBridge state. If secondary startup fails, investigate before further trials.
4. Compare physical key actions and repeated same-task Recents and Home transitions at comparable uptime and load. Verify portrait and landscape, screen sleep and wake, then sustained load and battery behavior. The earlier 2.77 s Home start-to-resume log gap is a single software trial and cannot establish physical latency.
