#!/system/bin/sh
# Run via the target's verified Android shell. No emulation or writes.
set -eu
[ "$(getprop ro.product.model)" = SM-T700 ] || exit 1
[ "$(getprop ro.product.device)" = klimtwifi ] || exit 1
base=/sys/class/thermal
policy=/sys/devices/system/cpu/cpufreq/policy0
device=
for d in "$base"/cooling_device*; do
    read -r kind < "$d/type"
    if [ "$kind" = cpufreq-cpu0 ]; then
        [ -z "$device" ] || exit 1
        device=$d
    fi
done
[ -n "$device" ] || exit 1
zones=
for z in "$base"/thermal_zone*; do
    read -r kind < "$z/type"
    case "$kind" in
        cpu[0-3]-thermal)
            zones="$zones $z"
            echo "ZONE ${z##*/} $kind"
            ;;
    esac
done
read -r levels < "$device/max_state"
read -r cpus < "$policy/related_cpus"
read -r frequencies < "$policy/scaling_available_frequencies"
echo "POLICY ${device##*/} $levels $cpus"
echo "FREQUENCIES $frequencies"
# Fields are uptime, four zone readings in the order above, cooling state,
# policy maximum, instantaneous frequency, then current online mask.
i=0
while [ "$i" -lt 80 ]; do
    read -r uptime _ < /proc/uptime
    row="SAMPLE $uptime"
    for z in $zones; do
        read -r temp < "$z/temp"
        row="$row $temp"
    done
    read -r state < "$device/cur_state"
    read -r limit < "$policy/scaling_max_freq"
    read -r current < "$policy/scaling_cur_freq"
    read -r online < /sys/devices/system/cpu/online
    echo "$row $state $limit $current $online"
    i=$((i + 1))
    sleep 1
done
for z in $zones; do
    for map in "$z"/cdev[0-9]*; do
        [ -L "$map" ] || continue
        read -r trip < "${map}_trip_point"
        read -r kind < "$map/type"
        read -r temp < "$z/trip_point_${trip}_temp"
        read -r hyst < "$z/trip_point_${trip}_hyst"
        echo "LINK ${z##*/} $trip $kind $temp $hyst"
    done
done
