import os
import unittest
from pathlib import Path

import cooling
from verify_cooling import verify


def capture(*samples):
    header = [
        "POLICY cooling_device0 11 0 1",
        "FREQUENCIES " + " ".join(str(x * 100000) for x in range(7, 19)),
    ]
    for i in range(4):
        header.append(f"ZONE z{i} cpu{i}-thermal")
        for j, t in enumerate((85000, 103000, 110000)):
            header.append(f"LINK z{i} {j} cpufreq-cpu0 {t} 10000")
    return "\n".join([*header, *samples])


HOT = "SAMPLE 140.1 87000 75000 71000 80000 6 1200000 1200000 0-1"
COOL = "SAMPLE 200 63000 62000 57000 55000 0 1800000 1000000 0-1"


class Checks(unittest.TestCase):
    def test_cap_and_release(self):
        for device in ("cooling_device0", "cooling_device2"):
            result = verify(capture(HOT, COOL).replace("cooling_device0", device))
            self.assertTrue(result["state6_at_first_trip_or_higher"])
            self.assertTrue(result["unrestricted_below_75_after_any_cap"])

    def test_registration_is_not_actuation(self):
        result = verify(capture(COOL))
        self.assertEqual(result["links"], 12)
        self.assertFalse(result["state6_at_first_trip_or_higher"])
        self.assertFalse(result["unrestricted_below_75_after_any_cap"])

    def test_next_sample_is_distinct_from_instantaneous_cap(self):
        trip = "SAMPLE 145.49 83000 72000 78000 85000 0 1800000 1800000 0-1"
        held = "SAMPLE 146.56 75000 70000 75000 77000 6 1200000 1200000 0-1"
        result = verify(capture(trip, held, COOL))
        self.assertEqual(result["state6_next_sample_after_trip"], 1)
        self.assertFalse(result["state6_at_first_trip_or_higher"])
        self.assertTrue(result["unrestricted_below_75_after_any_cap"])
        for first in (
            trip.replace("145.49", "140.00"),
            trip.replace("85000", "84000"),
            trip.replace("1800000", "1200000", 1),
        ):
            result = verify(capture(first, held))
            self.assertEqual(result["state6_next_sample_after_trip"], 0)
            self.assertFalse(result["unrestricted_below_75_after_any_cap"])

    def test_no_credit_for_wrong_limit_or_clock(self):
        for hot in (
            HOT.replace("1200000", "1800000", 1),
            HOT.replace("1200000 0-1", "1500000 0-1"),
        ):
            result = verify(capture(hot, COOL))
            self.assertEqual(result["inconsistent_limits"], 1)
            self.assertFalse(result["unrestricted_below_75_after_any_cap"])

    def test_hysteresis(self):
        held = HOT.replace("87000", "79000")
        self.assertEqual(verify(capture(held))["state6_with_limit"], 1)
        self.assertFalse(verify(capture(held))["state6_at_first_trip_or_higher"])
        self.assertFalse(
            verify(capture(HOT, COOL.replace("63000", "75000")))[
                "unrestricted_below_75_after_any_cap"
            ]
        )

    def test_fail_closed(self):
        for bad in (
            "LINK z0 1",
            "LINK z2 2",
            "ZONE z1",
            "cpufreq-cpu0",
            "10000",
            "1800000",
            "0-1",
            "POLICY",
        ):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                verify(capture(HOT, COOL).replace(bad, "bad", 1))
        with self.assertRaises(ValueError):
            verify(capture(COOL, HOT))
        with self.assertRaises(ValueError):
            verify(capture(COOL) + "\nLINK z0 0 cpufreq-cpu0 85000 10000")

    def test_wrong_image(self):
        with self.assertRaises(ValueError):
            cooling.pack(b"incorrect")
        with self.assertRaises(ValueError):
            cooling.compile_tree(b"incorrect")

    @unittest.skipUnless(
        os.getenv("KLIMT_THERMAL"), "private smp20 and thermal20 inputs required"
    )
    def test_exact_packed_image(self):
        root = Path(os.environ["KLIMT_THERMAL"])
        result = cooling.pack((root / "BOOT-before.img").read_bytes())
        for name, data in result.items():
            self.assertEqual(data, (root / "thermal20" / name).read_bytes(), name)
