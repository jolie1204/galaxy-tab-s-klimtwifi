#!/system/bin/sh
# Android shell only. Reads counters without changing CPU or device state.
set -eu
model=$(getprop ro.product.model)
[ "$model" = SM-T700 ] || exit 1
[ "$(getprop ro.product.device)" = klimtwifi ] || exit 1
echo "$model"
getprop sys.boot_completed
uname -r
cat /proc/uptime
for tag in possible present online offline; do
    echo "$tag=$(cat "/sys/devices/system/cpu/$tag")"
done
for i in 0 1; do
    cpu="/sys/devices/system/cpu/cpu$i"
    echo "cpu$i node=$(readlink "$cpu/of_node")"
done
for f in /dev/cpuset/foreground/effective_cpus \
    /sys/devices/system/cpu/cpufreq/policy*/scaling_cur_freq \
    /sys/class/thermal/thermal_zone*/type /sys/class/thermal/thermal_zone*/temp \
    /sys/class/thermal/cooling_device*/cur_state; do
    if [ -r "$f" ]; then
        echo "$f=$(cat "$f" 2>/dev/null || echo unavailable)"
    fi
done
for j in 1 2; do
    echo "SAMPLE $j"
    cat /proc/uptime
    grep -E '^cpu[0-9]+' /proc/stat
    grep -E 'CPU0|arch_timer|mct' /proc/interrupts
    if [ "$j" = 1 ]; then sleep 5; fi
done
