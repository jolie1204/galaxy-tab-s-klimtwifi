import unittest
from pathlib import Path

from verify import verify_layout, verify_manifest


class KeyTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(__file__).resolve().parent
        self.text = (self.root / "gpio-keys.kl").read_text()

    def test_device_files(self):
        verify_layout(self.text)
        verify_manifest(self.root / "AndroidManifest.xml")

    def test_reject_legacy_and_duplicate_codes(self):
        for bad in [
            self.text.replace("102", "172"),
            self.text + "key 102 HOME WAKE\n",
            self.text.replace("HOME ", "MOVE_HOME "),
        ]:
            with self.assertRaises(ValueError):
                verify_layout(bad)

    def test_keep_power_and_volume_controls(self):
        for bad in [
            self.text.replace("POWER", "WAKEUP"),
            self.text.replace("VOLUME_UP", "VOLUME_UP WAKE"),
            self.text.replace("VOLUME_DOWN", "VOLUME_UP"),
        ]:
            with self.assertRaises(ValueError):
                verify_layout(bad)


if __name__ == "__main__":
    unittest.main()
