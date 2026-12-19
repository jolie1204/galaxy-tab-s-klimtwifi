#include <assert.h>
#include "tap.h"

static bool tap(struct taps *s, int64_t start, int64_t duration) {
    assert(!contact(s, start, 1));
    return contact(s, start + duration, 0);
}

int main(void) {
    struct taps s = {0};
    assert(!tap(&s, 100, 40));
    assert(tap(&s, 240, 60));
    assert(!tap(&s, 370, 70));
    assert(!tap(&s, 861, 50));
    assert(!tap(&s, 938, 300));
    assert(!tap(&s, 1300, 50));
    assert(!tap(&s, 1360, 20));
    assert(!contact(&s, 1390, 0));
    assert(!tap(&s, 1430, 20));
    assert(!contact(&s, 1550, 2));
    assert(!tap(&s, 1600, 80));
    assert(tap(&s, 2100, 100));
}
