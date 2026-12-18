import hashlib
import io
import os
import struct
import unittest
import zipfile
from pathlib import Path

from wake_policy import DEX, HOME, POWER, build, change_policy


class PolicyTests(unittest.TestCase):
    def setUp(self):
        self.dex = bytearray(0x45CA00)
        self.dex[0x45A010 : 0x45A010 + len(POWER)] = POWER
        self.dex[0x45C914 : 0x45C914 + len(HOME)] = HOME

    def test_power_keeps_torch_check(self):
        change_policy(self.dex)
        pc = 0x45A014
        op, delta = struct.unpack_from("<Hh", self.dex, pc)
        self.assertEqual(op, 0x0638)
        self.assertEqual(pc + 2 * delta, 0x45A024)
        self.assertEqual(
            self.dex[0x45A024:0x45A034],
            bytes.fromhex("5246b445126032061c007020deac5400"),
        )

    def test_home_keeps_preference(self):
        change_policy(self.dex)
        self.assertEqual(
            self.dex[0x45C920:0x45C92C], bytes.fromhex("333208001302010038020400")
        )
        self.assertEqual(self.dex[0x45C930:0x45C936], bytes.fromhex("01525c92ed45"))

    def test_wrong_archive_or_site(self):
        with self.assertRaises(ValueError):
            build(b"another device")
        for offset in (0x45A010, 0x45C914):
            mutated = self.dex.copy()
            mutated[offset] ^= 1
            with self.assertRaises(ValueError):
                change_policy(mutated)

    @unittest.skipUnless(os.getenv("R10_SERVICES"), "private R10 archive needed")
    def test_exact_archive(self):
        data = Path(os.environ["R10_SERVICES"]).read_bytes()
        out = build(data)
        self.assertEqual(len(out), 25056813)
        self.assertEqual(
            hashlib.sha256(out).hexdigest(),
            "956e741b9663aa5837f78056b386c988939c9a4adb6413ecceea3755537bf0ed",
        )
        with (
            zipfile.ZipFile(io.BytesIO(data)) as a,
            zipfile.ZipFile(io.BytesIO(out)) as b,
        ):
            self.assertEqual(a.namelist(), b.namelist())
            for item in a.infolist():
                self.assertEqual(
                    item.header_offset, b.getinfo(item.filename).header_offset
                )
                if item.filename != DEX:
                    self.assertEqual(a.read(item), b.read(item.filename))
            original, updated = a.read(DEX), b.read(DEX)
            self.assertEqual(
                [i for i in range(32, len(original)) if original[i] != updated[i]],
                [0x45A016, 0x45C924, 0x45C926, 0x45C927],
            )
            self.assertEqual(updated[:8], original[:8])
            self.assertEqual(updated[12:32], hashlib.sha1(updated[32:]).digest())
        with self.assertRaises(ValueError):
            build(out)


if __name__ == "__main__":
    unittest.main()
