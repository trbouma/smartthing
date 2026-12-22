"""Drive the actual CLI with a simulated USB transport and disposable credits."""

import io
import json
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

import test_loader

from tools.journal import Journal
from tools.load import main


class Port:
    def __init__(self):
        self.buffer = bytearray()
        self.sent = []
        self.lines = [b"SMARTTHING/3", b"DISPLAY V1", b"SLOT " + b"a" * 64, b"LOADED"]

    def __enter__(self):
        return self

    def __exit__(self, *args):
        pass

    def write(self, data):
        self.buffer.extend(data)
        if self.buffer.endswith(b"\n"):
            self.sent.append(json.loads(self.buffer))
            self.buffer.clear()
        return len(data)

    def readline(self, *args):
        return self.lines.pop(0) + b"\n"


class Standalone(unittest.TestCase):
    def exercise(self, args, inputs, hidden):
        with (
            patch("sys.argv", ["load.py", "--port", "test", "--standalone", *args]),
            patch("tools.load.comports", return_value=[]),
            patch("tools.load.time.sleep"),
            patch("tools.load.serial.Serial", return_value=self.port),
            patch("tools.load.getpass.getpass", side_effect=hidden),
            patch("builtins.input", side_effect=inputs),
            redirect_stdout(io.StringIO()) as output,
        ):
            main()
        self.assertNotIn("cashuB", output.getvalue())
        self.assertNotIn("test-password", output.getvalue())
        return self.port.sent[-1]

    def setUp(self):
        self.port = Port()

    def test_usb_load_then_disconnect(self):
        packet = self.exercise(
            ["--fund"],
            ["test-ssid", ""],
            ["test-password", test_loader.TestBudget.bundle([64, 32, 4])],
        )
        self.assertTrue(packet["standalone"])
        self.assertEqual(packet["amount"], 100)
        self.assertEqual(len(packet["key"]), 64)

    def test_supported_displays_share_the_loader(self):
        for display in (b"DISPLAY V2", b"DISPLAY CROWPANEL"):
            with self.subTest(display=display):
                self.port = Port()
                self.port.lines[1] = display
                self.test_usb_load_then_disconnect()

    def test_unknown_display_stops_before_loading(self):
        self.port.lines[1] = b"DISPLAY UNKNOWN"
        with self.assertRaisesRegex(SystemExit, "display"):
            self.exercise(["--fund"], [], [])
        self.assertEqual(self.port.sent, [{"cmd": "hello"}])

    def test_busy_does_not_take_a_token(self):
        self.port.lines[2] = b"BUSY " + b"a" * 64
        with self.assertRaises(SystemExit):
            self.exercise(["--fund"], [], [])
        self.assertEqual(len(self.port.sent), 2)

    def test_move_pending(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "budget"
            password = "test passphrase"
            j = Journal(path, password, False)
            j.start(test_loader.example(), 1, "Why?")
            j.prepare(j.state["key"], "")
            j.lock.close()
            packet = self.exercise(
                ["--resume", "--journal", str(path)],
                ["test-ssid", "MOVE"],
                [password, "test-password"],
            )
            self.assertEqual(packet["key"], j.state["key"])
            self.assertTrue(packet["pending"])
            with self.assertRaises(SystemExit):
                Journal(path, password, True)

    def test_switch_only_sends_seed(self):
        for mode, seed in (("haiku", "The first snow of winter"), ("why", "Why rain?")):
            self.port = Port()
            self.port.lines[2] = b"MODES why haiku"
            packet = self.exercise(
                ["--switch", "--mode", mode], ["" if mode == "haiku" else seed], []
            )
            self.assertEqual(packet, {"cmd": "switch", "mode": mode, "question": seed})
            self.assertEqual(
                [p["cmd"] for p in self.port.sent], ["hello", "modes", "switch"]
            )

    def test_haiku_funding(self):
        self.port.lines.insert(3, b"MODES why haiku")
        packet = self.exercise(
            ["--fund", "--mode", "haiku"],
            ["network", "A pond"],
            ["test-password", test_loader.example()],
        )
        self.assertEqual(
            (packet["mode"], packet["question"], packet["amount"]),
            ("haiku", "A pond", 1),
        )

    def test_pending_mode_cannot_change(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "budget"
            password = "test passphrase"
            j = Journal(path, password, False)
            j.start(test_loader.example(), 1, "A pond", "haiku")
            j.prepare(j.state["key"], "")
            j.lock.close()
            original = path.read_bytes()
            with self.assertRaisesRegex(SystemExit, "saved mode"):
                self.exercise(
                    ["--resume", "--journal", str(path), "--mode", "why"],
                    [],
                    [password],
                )
            self.assertEqual(path.read_bytes(), original)
            self.port = Port()
            self.port.lines.insert(3, b"MODES why haiku")
            packet = self.exercise(
                ["--resume", "--journal", str(path)],
                ["network", "MOVE"],
                [password, "test-password"],
            )
            self.assertEqual(packet["mode"], "haiku")
            self.assertEqual(packet["key"], j.state["key"])
            self.assertTrue(packet["pending"])

    def test_trivia_switch(self):
        for hourly in (True, False):
            self.port = Port()
            self.port.lines[2] = b"TRIVIA hourly"
            args = ["--switch", "--mode", "trivia"]
            if hourly:
                args.append("--hourly")
            packet = self.exercise(args, [], [])
            self.assertEqual(packet.get("hourly", False), hourly)
            self.assertEqual(packet["mode"], "trivia")
            self.assertTrue(packet["question"])
            self.assertNotIn("token", packet)

    def test_trivia_standalone(self):
        self.port.lines.insert(3, b"TRIVIA hourly")
        packet = self.exercise(
            ["--fund", "--mode", "trivia", "--hourly"],
            ["network"],
            ["test-password", test_loader.example()],
        )
        self.assertTrue(packet["hourly"])
        self.assertEqual(packet["amount"], 1)

    def test_disallow_hourly_why(self):
        with patch("sys.stderr", io.StringIO()), self.assertRaises(SystemExit):
            self.exercise(["--switch", "--mode", "why", "--hourly"], [], [])
        self.assertFalse(self.port.sent)
