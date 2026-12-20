"""Verify SM-T700 cooling links separately from observed thermal transitions."""

import sys
from collections import Counter
from pathlib import Path

TRIPS = (85000, 103000, 110000)
LIMITS = {0: 1800000, 6: 1200000, 9: 900000, 11: 700000}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def verify(text):
    rows = [line.split() for line in text.splitlines() if line.strip()]

    def lines(tag):
        return [row[1:] for row in rows if row[0] == tag]

    policies = lines("POLICY")
    require(
        len(policies) == 1
        and len(policies[0]) == 4
        and policies[0][0].removeprefix("cooling_device").isdigit()
        and policies[0][0].startswith("cooling_device")
        and policies[0][1:] == ["11", "0", "1"],
        "shared CPU policy",
    )
    require(
        lines("FREQUENCIES") == [list(map(str, range(700000, 1800001, 100000)))],
        "OPP table",
    )
    zones = lines("ZONE")
    require(
        len(zones) == 4
        and len({node for node, _ in zones}) == 4
        and {label for _, label in zones} == {f"cpu{i}-thermal" for i in range(4)},
        "four CPU sensors",
    )
    expected = Counter(
        (node, str(idx), "cpufreq-cpu0", str(trip), "10000")
        for node, _ in zones
        for idx, trip in enumerate(TRIPS)
    )
    require(
        Counter(map(tuple, lines("LINK"))) == expected,
        "12 distinct CPU cooling bindings",
    )
    samples = lines("SAMPLE")
    require(bool(samples), "no observations")
    last = -1
    peak = 0
    seen_cap = False
    crossing = False
    mismatches = 0
    capped = 0
    states = Counter()
    previous = None
    next_sample_caps = 0
    unrestricted_after_cap = False
    for row in samples:
        uptime, *temperatures, state, limit, current, online = row
        require(
            online == "0-1" and len(temperatures) == 4 and float(uptime) > last,
            "sample identity or order",
        )
        last = float(uptime)
        hottest = max(map(int, temperatures))
        peak = max(hottest, peak)
        state, limit, current = map(int, (state, limit, current))
        require(state in LIMITS, "unexpected CPU cooling state")
        states[state] += 1
        if hottest >= TRIPS[0]:
            crossing = True
        # Readings are sequential. Only use internally consistent observations.
        if limit != LIMITS[state] or not 0 < current <= limit:
            mismatches += 1
            previous = None
            continue
        if state == 6:
            capped += 1
            # A fall in temperature may precede the next userspace sample.
            # Keep adjacent observations separate from simultaneous evidence.
            if previous is not None:
                when, prior_state, prior_peak = previous
                if (
                    prior_state == 0
                    and TRIPS[0] <= prior_peak < TRIPS[1]
                    and last - when <= 2
                ):
                    next_sample_caps += 1
        previous = last, state, hottest
        if state == 6 and TRIPS[0] <= hottest < TRIPS[1]:
            seen_cap = True
        if capped and state == 0 and hottest < TRIPS[0] - 10000:
            unrestricted_after_cap = True
    return {
        "links": 12,
        "samples": len(samples),
        "peak_mC": peak,
        "inconsistent_limits": mismatches,
        "state6_with_limit": capped,
        "states": dict(states),
        "at_or_above_85": crossing,
        "state6_at_first_trip_or_higher": seen_cap,
        "state6_next_sample_after_trip": next_sample_caps,
        "unrestricted_below_75_after_any_cap": unrestricted_after_cap,
    }


if __name__ == "__main__":
    print(verify(Path(sys.argv[1]).read_text()))
