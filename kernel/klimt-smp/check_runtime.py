"""Offline verification of two consecutive SM-T700 Android CPU samples."""

import re
import sys
from pathlib import Path


def require(condition, message):
    if not condition:
        raise ValueError(message)


def sample(block):
    rows = re.findall(r"^cpu(\d+) +([\d ]+)$", block, re.MULTILINE)
    require([key for key, _ in rows] == ["0", "1"], "unexpected CPU counters")
    counters = [list(map(int, values.split())) for _, values in rows]
    require(all(len(row) >= 7 for row in counters), "truncated CPU counters")
    require(
        len(re.findall(r"^ *CPU0 +CPU1 *$", block, re.MULTILINE)) == 1, "IRQ columns"
    )
    # Exynos MCT has two local IRQs. The comparator and arch_timer can both be idle.
    ticks = []
    for cpu in (0, 1):
        matches = re.findall(
            rf"^ *([0-9]+): +([0-9]+) +([0-9]+) +[^\n]*\bmct_tick{cpu} *$",
            block,
            re.MULTILINE,
        )
        require(len(matches) == 1, f"missing or duplicate mct_tick{cpu}")
        irq, *values = map(int, matches[0])
        ticks.append((irq, values[cpu]))
    require(ticks[0][0] != ticks[1][0], "duplicate timer IRQ")
    return counters, ticks


def verify(text):
    sections = re.split(r"^SAMPLE ([12])$", text, flags=re.MULTILINE)
    require(len(sections) == 5 and sections[1::2] == ["1", "2"], "sample order")
    header, _, first, _, second = sections
    require(
        header.startswith("SM-T700\n1\n6.12.118-klimt-adbreturn1\n"), "boot identity"
    )
    for field in ("possible", "present", "online"):
        require(re.findall(rf"^{field}=(.*)$", header, re.MULTILINE) == ["0-1"], field)
    for cpu in (0, 1):
        require(
            re.search(rf"^cpu{cpu} node=.*/cpus/cpu@{cpu}$", header, re.MULTILINE),
            "node mapping",
        )
    a, before = sample(first)
    b, after = sample(second)
    results = []
    for cpu in (0, 1):
        require(before[cpu][0] == after[cpu][0], "timer IRQ changed")
        ticks = after[cpu][1] - before[cpu][1]
        require(ticks > 0, f"CPU{cpu} local timer stalled")
        delta = [b[cpu][i] - a[cpu][i] for i in range(4)]
        require(min(delta) >= 0 and sum(delta[:3]) > 0, f"CPU{cpu} missing work")
        results.append((sum(delta[:3]), delta[3], ticks))
    return results


if __name__ == "__main__":
    for filename in sys.argv[1:]:
        for cpu, (busy, idle, timers) in enumerate(verify(Path(filename).read_text())):
            print(f"{filename} CPU{cpu} work={busy} idle={idle} mct={timers}")
