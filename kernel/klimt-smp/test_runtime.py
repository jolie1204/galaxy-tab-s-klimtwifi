import unittest

from check_runtime import verify

HEADER = """SM-T700
1
6.12.118-klimt-adbreturn1
possible=0-1
present=0-1
online=0-1
cpu0 node=../../cpus/cpu@0
cpu1 node=../../cpus/cpu@1
"""


def counters(n):
    return f"""SAMPLE {n}
cpu0 {n} 0 2 5 0 0 0 0
cpu1 1 0 {2 * n} 5 0 0 0 0
           CPU0       CPU1
 57:          0          0  COMBINER 187 Edge      mct_comp_irq
 58:         {11 * n}          0 GIC-0 152 Level     mct_tick0
 59:          0         {12 * n} GIC-0 153 Level     mct_tick1
 68:          0          0 GIC-0 27 Level arch_timer
"""


class Runtime(unittest.TestCase):
    def test_per_core_channels(self):
        self.assertEqual(
            verify(HEADER + counters(1) + counters(2)), [(1, 0, 11), (2, 0, 12)]
        )

    def test_reject_unqualified_boot(self):
        for old, new in (
            ("online=0-1", "online=0"),
            ("cpu@1", "cpu@100"),
            ("SM-T700", "SM-T280"),
            ("1\n6.12", "0\n6.12"),
        ):
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify(HEADER.replace(old, new) + counters(1) + counters(2))

    def test_reject_stale_or_wrong_timer(self):
        for old, new in (
            ("24 GIC", "12 GIC"),
            ("22          0", "0          22"),
            ("tick1", "tick0"),
            ("59:", "58:"),
            ("CPU0       CPU1", "CPU1       CPU0"),
        ):
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify(HEADER + counters(1) + counters(2).replace(old, new))

    def test_reject_idle_only_or_reset(self):
        for replacement in ("1 0 2 15", "0 0 6 15"):
            with self.subTest(replacement=replacement), self.assertRaises(ValueError):
                verify(
                    HEADER + counters(1) + counters(2).replace("1 0 4 5", replacement)
                )
