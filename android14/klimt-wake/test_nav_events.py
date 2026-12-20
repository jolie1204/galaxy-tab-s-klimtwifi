import unittest

from nav_events import verify

SYNC = "0000 0000 00000000"
SCAN = "0004 0004 00000000"
DOWN = "0001 0244 00000001"
UP = "0001 0244 00000000"


class NavigationTests(unittest.TestCase):
    def test_physical_pairs(self):
        verify("HOME", ["0001 0066 00000001", SYNC, "0001 0066 00000000", SYNC])
        verify("BACK", [SCAN, "0001 009e 00000001", SYNC, "0001 009e 00000000", SYNC])
        verify("APP_SWITCH", [SCAN, DOWN, SYNC, SCAN, UP, SYNC])

    def test_ambiguous_release_or_incomplete_stream_fails(self):
        for rows in [
            [],
            [DOWN, SYNC],
            [UP, SYNC],
            [DOWN, UP, SYNC],
            [DOWN, SYNC, UP],
            [DOWN, SYNC, "0001 009e 00000001", SYNC],
            [DOWN, SYNC, "0001 0244 00000002", SYNC, UP, SYNC],
            [DOWN, "0000 0003 00000000", UP, SYNC],
            [DOWN, SYNC, UP, SYNC] * 2,
            ["0003 0035 00000001", DOWN, SYNC, UP, SYNC],
            ["invalid"],
        ]:
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                verify("APP_SWITCH", rows)
