"""Protect the installed journal location when adding board targets."""

import configparser
import csv
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class Targets(unittest.TestCase):
    def test_default_and_flash_boundaries(self):
        config = configparser.ConfigParser(interpolation=None)
        config.read(ROOT / "platformio.ini")
        self.assertEqual(config["platformio"]["default_envs"], "smartthing")
        for target, mib, journal in (
            ("smartthing", 16, 0xC90000),
            ("crowpanel", 8, 0x7B0000),
        ):
            with self.subTest(target=target):
                env = config["env:" + target]
                self.assertEqual(env["board_upload.flash_size"], f"{mib}MB")
                path = ROOT / env["board_build.partitions"]
                end = 0x9000
                sessions = []
                for row in csv.reader(path.read_text().splitlines()):
                    if not row or row[0].startswith("#"):
                        continue
                    name, kind, subtype, offset, size = row[:5]
                    start, length = int(offset, 0), int(size, 0)
                    self.assertGreaterEqual(start, end)
                    self.assertGreater(length, 0)
                    end = start + length
                    self.assertLessEqual(end, mib * 1024 * 1024)
                    if name == "smart":
                        sessions.append((kind, subtype, start, length))
                self.assertEqual(sessions, [("data", "nvs", journal, 0x40000)])
