// Unprivileged, boot-local SM-T700 helper. No input grabbing or wake locks.
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/system_properties.h>
#include <time.h>
#include <unistd.h>
#include "tap.h"

static bool restrict_events(int fd) {
    unsigned int types = 1u << EV_KEY;
    unsigned int keys[(KEY_CNT + 31) / 32] = {0};
    keys[BTN_TOUCH / 32] = 1u << (BTN_TOUCH % 32);
    struct input_mask type = {0, sizeof(types), (uintptr_t)&types};
    struct input_mask key = {EV_KEY, sizeof(keys), (uintptr_t)keys};
    int clock = CLOCK_MONOTONIC;
    return ioctl(fd, EVIOCSMASK, &type) == 0 &&
           ioctl(fd, EVIOCSMASK, &key) == 0 &&
           ioctl(fd, EVIOCSCLOCKID, &clock) == 0;
}

static int64_t now_ms(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) exit(4);
    return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
}

int main(int argc, char **argv) {
    char model[PROP_VALUE_MAX], name[128] = {0};
    if (!__system_property_get("ro.product.model", model) || strcmp(model, "SM-T700"))
        return 1;
    int fd = open("/dev/input/event0", O_RDONLY | O_CLOEXEC);
    if (fd < 0 || ioctl(fd, EVIOCGNAME(sizeof(name)), name) < 0 ||
        strcmp(name, "Synaptics s5707") || !restrict_events(fd)) return 2;
    if (argc == 2 && !strcmp(argv[1], "--check")) return 0;
    if (argc != 1) return 1;
    int lock = open("/proc/self/exe", O_RDONLY | O_CLOEXEC);
    if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB)) return 3;
    struct taps taps = {0};
    struct input_event event;
    int64_t after = now_ms();
    while (read(fd, &event, sizeof(event)) == sizeof(event)) {
        if (event.type == EV_SYN && event.code == SYN_DROPPED) taps = (struct taps){0};
        if (event.type != EV_KEY || event.code != BTN_TOUCH) continue;
        const int64_t ms = event.input_event_sec * 1000LL + event.input_event_usec / 1000;
        if (ms < after || now_ms() - ms > 500) {
            taps = (struct taps){0};
            continue;
        }
        if (contact(&taps, ms, event.value)) {
            // Test once per pair. WAKEUP cannot send a tap, sleep or unlock.
            (void)system("/system/bin/dumpsys -t 2 power | /system/bin/grep -q "
                         "'^  mWakefulness=Asleep$' && /system/bin/input keyevent KEYCODE_WAKEUP");
            after = now_ms() + 750;
        }
    }
    return 5;
}
