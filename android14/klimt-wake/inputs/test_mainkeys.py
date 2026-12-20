"""Regression checks against private R10 property files, with no ADB actions."""

import os
import unittest
from pathlib import Path

from mainkeys import override


@unittest.skipUnless(os.getenv("KLIMT_R10_PROPS"), "private R10 properties required")
class MainkeysTests(unittest.TestCase):
    def setUp(self):
        root = Path(os.environ["KLIMT_R10_PROPS"])
        self.system = (root / "build.live").read_bytes()
        self.product = (root / "product.src").read_bytes()

    def test_only_one_override(self):
        result = override(self.system, self.product)
        line = b"qemu.hw.mainkeys=1\n"
        self.assertEqual(result.count(line), 1)
        self.assertEqual(result.replace(line, b""), self.product)
        with self.assertRaises(ValueError):
            override(self.system, result)

    def test_wrong_base(self):
        for system, product in (
            (self.system + b"!", self.product),
            (self.system, self.product + b"!"),
        ):
            with self.assertRaises(ValueError):
                override(system, product)
