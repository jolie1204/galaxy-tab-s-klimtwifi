import lzma
import os
import struct
import unittest
from pathlib import Path

import prepare as p


class Guards(unittest.TestCase):
    def setUp(self):
        self.before = {
            b"CONFIG_CMDLINE": b'"maxcpus=1 console=test"',
            b"CONFIG_CMDLINE_FORCE": b"y",
            b"CONFIG_SMP": b"y",
        }
        self.after = self.before | {
            b"CONFIG_CMDLINE": b'"nr_cpus=2 maxcpus=2 console=test"'
        }

    def test_exact_limits(self):
        self.assertEqual(
            p.check_config(self.before, self.after), p.LIMIT + b"console=test"
        )
        for cmd in (
            b"maxcpus=2",
            b"nr_cpus=2",
            b"nr_cpus=8 maxcpus=2",
            b"nr_cpus=2 maxcpus=4",
        ):
            with self.subTest(cmd=cmd), self.assertRaises(ValueError):
                p.check_config(
                    self.before,
                    self.after | {b"CONFIG_CMDLINE": b'"' + cmd + b' console=test"'},
                )

    def test_unrelated_drift(self):
        for key in (
            b"CONFIG_CMDLINE_FORCE",
            b"CONFIG_SMP",
            b"CONFIG_RUST",
            b"CONFIG_NEW",
        ):
            with self.subTest(key=key), self.assertRaises(ValueError):
                p.check_config(self.before, self.after | {key: b"n"})

    def test_wrong_base(self):
        with self.assertRaisesRegex(ValueError, "wrong nav20"):
            p.pack(b"other", b"", b"")

    def test_bounded_slot(self):
        raw = b"kernel data"
        encoded = lzma.compress(raw)
        spec = (3, 100, lzma.FORMAT_XZ)
        old = b"old" + bytes(101) + b"tail"
        result = p.replace(old, spec, raw, encoded)
        self.assertEqual(result[:3], b"old")
        self.assertEqual(result[104:], b"tail")
        self.assertEqual(p.expand(result, spec), raw)
        with self.assertRaisesRegex(ValueError, "overflow"):
            p.replace(old, spec, raw, bytes(98))
        with self.assertRaisesRegex(ValueError, "size"):
            p.expand(result[:100] + struct.pack("<I", 1) + result[104:], spec)
        with self.assertRaisesRegex(ValueError, "padding"):
            p.expand(result[:99] + b"x" + result[100:], spec)

    @unittest.skipUnless(os.getenv("KLIMT_SMP_TRIAL"), "private trial required")
    def test_exact_trial(self):
        d = Path(os.environ["KLIMT_SMP_TRIAL"])
        boot = (d / "BOOT.img").read_bytes()
        self.assertEqual(p.sha(boot), p.TRIAL)
        inner = p.expand(boot[p.PAGE : p.PAGE + p.SIZE], p.OUTER)
        self.assertEqual(p.sha(inner[-57272:]), p.DTB)
        image = p.expand(inner, p.INNER)
        self.assertEqual(p.sha(image), p.IMAGE)
        cpio = (d / "diagnostic.cpio").read_bytes()
        self.assertEqual(p.sha(cpio), p.CPIO)
        self.assertEqual(image.count(cpio), 1)
        self.assertTrue(p.config(image)[b"CONFIG_CMDLINE"].startswith(b'"' + p.LIMIT))
