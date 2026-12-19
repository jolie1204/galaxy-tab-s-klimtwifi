// Two short contacts with a distinct release. No position or gesture history.
#pragma once
#include <stdbool.h>
#include <stdint.h>

struct taps {
    int64_t down, last_up;
    bool pressed, waiting;
};

static bool contact(struct taps *s, int64_t ms, int value) {
    if (value == 1 && !s->pressed) {
        s->pressed = true;
        s->down = ms;
        return false;
    }
    if (value != 0 || !s->pressed || ms - s->down < 10 || ms - s->down > 270) {
        *s = (struct taps){0};
        return false;
    }
    const bool pair = s->waiting && s->down - s->last_up >= 25 &&
                      s->down - s->last_up <= 420;
    *s = (struct taps){.waiting = !pair, .last_up = ms};
    return pair;
}
