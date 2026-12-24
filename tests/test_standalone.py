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
            cmd = self.sent[-1]["cmd"]
            if cmd == "status":
                self.lines.insert(0, b"FUNDED")
            elif cmd == "balances":
                self.lines.insert(0, b"ACTIVE 5 RESERVE 3 COUNT 1")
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
            patch("builtins.input", side_effect=["y", *inputs]),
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

    def test_explicit_target_matches(self):
        for display, target in ((b"DISPLAY V1", "waveshare"), (b"DISPLAY V2", "waveshare"),
                                (b"DISPLAY CROWPANEL", "crowpanel")):
            with self.subTest(display=display):
                self.port = Port()
                self.port.lines[1] = display
                self.exercise(["--target", target], ["test-ssid", ""], ["test-password"])

    def test_wrong_target_stops_before_session_access(self):
        for display, target in ((b"DISPLAY V2", "crowpanel"), (b"DISPLAY CROWPANEL", "waveshare")):
            self.port = Port()
            self.port.lines[1] = display
            with self.assertRaisesRegex(SystemExit, "Target mismatch"):
                self.exercise(["--target", target, "--fund"], [], [])
            self.assertEqual(self.port.sent, [{"cmd": "hello"}])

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
                [p["cmd"] for p in self.port.sent], ["hello", "status", "balances", "modes", "switch"]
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

    def test_chatterbox_preserves_existing_funds_on_switch(self):
        self.port.lines[2] = b"CHATTERBOX 600"
        packet = self.exercise(["--switch", "--mode", "chatterbox"], ["What if cats could talk?"], [])
        self.assertEqual(packet, {"cmd": "switch", "mode": "chatterbox",
                                  "question": "What if cats could talk?"})
        self.assertEqual([p["cmd"] for p in self.port.sent],
                         ["hello", "chatterbox", "status", "balances", "switch"])

    def test_chatterbox_new_board(self):
        self.port.lines[1] = b"DISPLAY V2"
        self.port.lines.insert(2, b"CHATTERBOX 600")
        packet = self.exercise(["--mode", "chatterbox", "--fund"], ["ssid", ""],
                               ["test-password", test_loader.TestBudget.bundle([2, 1])])
        self.assertEqual(packet["amount"], 3)
        self.assertTrue(packet["standalone"])
        self.assertEqual(packet["mode"], "chatterbox")
        self.assertIn("two friends", packet["question"])

    def test_crowpanel_chatterbox(self):
        self.port.lines[1] = b"DISPLAY CROWPANEL"
        self.port.lines.insert(2, b"CHATTERBOX 600")
        args = ["--target", "crowpanel", "--mode", "chatterbox"]
        packet = self.exercise(args, ["ssid", "Moon"], ["test-password"])
        self.assertEqual(packet["mode"], "chatterbox")
        self.assertTrue(packet["standalone"])
        self.assertEqual(packet["amount"], 0)  # Ready for a Bluetooth top-up.
        self.port = Port()
        self.port.lines[1:3] = [b"DISPLAY CROWPANEL", b"CHATTERBOX 600"]
        packet = self.exercise([*args, "--switch"], ["Moon"], [])
        self.assertEqual(packet, {"cmd":"switch", "mode":"chatterbox", "question":"Moon"})

    def test_float_requires_opt_in_and_capable_crowpanel(self):
        args = ["--target", "crowpanel", "--mode", "chatterbox", "--float-budget", "3", "--float-floor", "2"]
        self.port.lines[1:3] = [b"DISPLAY CROWPANEL", b"FLOAT 1", b"CHATTERBOX 600"]
        packet = self.exercise([*args, "--switch"], ["Moon"], [])
        self.assertEqual(packet["float"], {"left": 3, "floor": 2})
        self.port = Port()
        self.port.lines[1:3] = [b"DISPLAY CROWPANEL", b"REJECT"]
        with self.assertRaises(SystemExit):
            self.exercise([*args, "--switch"], [], [])
        self.assertEqual([m["cmd"] for m in self.port.sent], ["hello", "float_probe"])

    def test_chatterbox_wrong_target(self):
        with self.assertRaises(SystemExit):
            self.exercise(["--target", "crowpanel", "--switch", "--mode", "chatterbox"], [], [])
        self.assertEqual(self.port.sent, [{"cmd":"hello"}])

    def test_chatterbox_rejects_old_firmware(self):
        for display, reply in ((b"DISPLAY CROWPANEL", b"REJECT"), (b"DISPLAY V1", b"REJECT"),
                               (b"DISPLAY V1", b"CHATTERBOX 60")):
            self.port = Port()
            self.port.lines[1] = display
            self.port.lines[2] = reply
            with self.assertRaises(SystemExit):
                self.exercise(["--switch", "--mode", "chatterbox"], [], [])
            self.assertTrue(all(p["cmd"] in ("hello", "chatterbox") for p in self.port.sent))

    def test_chatterbox_rejects_journal_resume_and_hourly(self):
        for option in ("--resume", "--hourly"):
            with self.assertRaises(SystemExit):
                self.exercise(["--mode", "chatterbox", option], [], [])
        self.assertEqual(self.port.sent, [])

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

    def test_blockmonitor_switch_both_boards(self):
        for display in (b"DISPLAY V1", b"DISPLAY V2", b"DISPLAY CROWPANEL"):
            self.port = Port()
            self.port.lines[1:3] = [display, b"BLOCKMONITOR 600"]
            packet = self.exercise(["--switch", "--mode", "blockmonitor"], [], [])
            self.assertEqual(packet["mode"], "blockmonitor")
            self.assertEqual(set(packet), {"cmd", "mode", "question"})
            self.assertEqual([p["cmd"] for p in self.port.sent],
                             ["hello", "blockmonitor", "status", "balances", "switch"])

    def test_blockmonitor_empty_setup(self):
        self.port.lines.insert(2, b"BLOCKMONITOR 600")
        packet = self.exercise(["--mode", "blockmonitor"], ["test-ssid"], ["test-password"])
        self.assertTrue(packet["standalone"])
        self.assertEqual(packet["amount"], 0)
        self.assertEqual(packet["token"], "")

    def test_blockmonitor_requires_firmware_and_excludes_payment(self):
        for flag in ("--fund", "--resume", "--hourly"):
            with self.assertRaises(SystemExit), patch("sys.stderr", io.StringIO()):
                self.exercise(["--mode", "blockmonitor", flag], [], [])
        self.assertFalse(self.port.sent)
        self.port.lines[2] = b"REJECT"
        with self.assertRaisesRegex(SystemExit, "firmware"):
            self.exercise(["--mode", "blockmonitor"], [], [])
        self.assertEqual(self.port.sent, [{"cmd": "hello"}, {"cmd": "blockmonitor"}])

    def test_brief_requires_crowpanel(self):
        with self.assertRaisesRegex(SystemExit, "CrowPanel"):
            self.exercise(["--mode", "brief", "--fund"], [], [])
        self.assertEqual(self.port.sent, [{"cmd": "hello"}])

    def test_ten_minute_brief_switch(self):
        self.port.lines[1:3] = [b"DISPLAY CROWPANEL", b"BRIEF 1", b"BRIEF MIX 600"]
        packet = self.exercise(["--switch", "--mode", "brief", "--brief-10m"], [], [])
        self.assertTrue(packet["briefTen"])
        self.assertNotIn("dailyMix",packet)
        self.assertEqual(packet["timezone"], "America/Toronto")
        self.assertFalse({"ssid", "password", "token", "amount"} & packet.keys())

    def test_daily_collection_requires_opt_in_and_support(self):
        args = ["--switch", "--mode", "brief", "--brief-10m", "--daily-collection"]
        self.port.lines[1:3] = [b"DISPLAY CROWPANEL", b"BRIEF 1", b"BRIEF MIX 600", b"DAILY MIX 1"]
        packet = self.exercise(args, [], [])
        self.assertTrue(packet["dailyMix"])
        self.assertFalse({"ssid", "password", "token", "amount"} & packet.keys())

    def test_daily_collection_rejects_old_firmware(self):
        self.port.lines[1:3] = [b"DISPLAY CROWPANEL", b"BRIEF 1", b"BRIEF MIX 600", b"REJECT"]
        with self.assertRaises(SystemExit):
            self.exercise(["--switch", "--mode", "brief", "--brief-10m", "--daily-collection"], [], [])
        self.assertEqual(self.port.sent[-1], {"cmd": "daily_probe"})

    def test_ten_minute_brief_needs_capable_firmware(self):
        self.port.lines[1:3] = [b"DISPLAY CROWPANEL", b"BRIEF 1", b"REJECT"]
        with self.assertRaises(SystemExit):
            self.exercise(["--switch", "--mode", "brief", "--brief-10m"], [], [])
        self.assertEqual(self.port.sent[-1], {"cmd": "brief_interval"})

    def test_brief_switch_retains_funds(self):
        self.port.lines[1:3] = [b"DISPLAY CROWPANEL", b"BRIEF 1"]
        packet = self.exercise(["--switch", "--mode", "brief"], [], [])
        self.assertEqual(packet["mode"], "brief")
        self.assertEqual(packet["timezone"], "America/Toronto")
        self.assertEqual(set(packet), {"cmd", "mode", "question", "timezone"})

    def test_brief_without_funding_and_with_funding(self):
        for fund in (False, True):
            self.port = Port()
            self.port.lines[1:2] = [b"DISPLAY CROWPANEL", b"BRIEF 1"]
            packet = self.exercise(
                ["--mode", "brief", "--timezone", "UTC"] + (["--fund"] if fund else []),
                ["network"],
                ["test-password"] + ([test_loader.example()] if fund else []),
            )
            self.assertEqual(packet["amount"], int(fund))
            self.assertEqual(packet["timezone"], "UTC")
            self.assertTrue(packet["standalone"])
            self.assertNotIn("hourly", packet)

    def test_brief_does_not_replace_a_recovery(self):
        for flag in ("--resume", "--hourly"):
            with patch("sys.stderr", io.StringIO()), self.assertRaises(SystemExit):
                self.exercise(["--mode", "brief", flag], [], [])
            self.assertFalse(self.port.sent)

    def test_decline_before_credentials_journal_or_writes(self):
        cases = [
            [], ["--fund"], ["--resume"], ["--standalone", "--fund"],
            ["--standalone", "--resume"], ["--switch", "--mode", "why"],
            ["--wifi"], ["--forget"], ["--switch", "--mode", "brief"],
        ]
        for args in cases:
            for answer in ("", "n", "maybe", EOFError(), KeyboardInterrupt()):
                with self.subTest(args=args, answer=answer):
                    port = Port()
                    if "brief" in args:
                        port.lines[1:2] = [b"DISPLAY CROWPANEL", b"BRIEF 1"]
                    with (
                        patch("sys.argv", ["load.py", "--port", "test", *args]),
                        patch("tools.load.comports", return_value=[]),
                        patch("tools.load.time.sleep"),
                        patch("tools.load.serial.Serial", return_value=port),
                        patch("tools.load.Journal") as journal,
                        patch("tools.load.getpass.getpass") as secret,
                        patch("builtins.input", side_effect=[answer]) as confirm,
                        redirect_stdout(io.StringIO()) as output,
                        self.assertRaisesRegex(SystemExit, "Cancelled"),
                    ):
                        main()
                    confirm.assert_called_once_with("Proceed with this device? [y/N] ")
                    secret.assert_not_called()
                    journal.assert_not_called()
                    self.assertTrue(all(m["cmd"] in {"hello", "slot", "status", "balances", "brief"}
                                        for m in port.sent))
                    text = output.getvalue()
                    self.assertIn("Port       test", text)
                    self.assertIn("SMARTTHING/3", text)
                    self.assertNotIn("a" * 64, text)
                    if "brief" in args:
                        self.assertIn("CrowPanel", text)
                        self.assertIn("World Brief", text)
                        self.assertIn("8 credits (5 active, 3 reserve)", text)
                    if "--resume" in args:
                        self.assertIn("From saved journal", text)

    def test_auto_selected_port_also_needs_confirmation(self):
        from types import SimpleNamespace
        board = SimpleNamespace(vid=0x303A, pid=0x1001, device="/dev/cu.test")
        self.port.lines[2:] = [b"LOADED"]
        with (
            patch("sys.argv", ["load.py", "--wifi"]),
            patch("tools.load.comports", return_value=[board]),
            patch("tools.load.time.sleep"),
            patch("tools.load.serial.Serial", return_value=self.port),
            patch("tools.load.getpass.getpass", return_value="test-password"),
            patch("builtins.input", side_effect=[" YES ", "wifi"]),
            redirect_stdout(io.StringIO()) as output,
        ):
            main()
        self.assertIn("/dev/cu.test", output.getvalue())
        self.assertIn("Waveshare AMOLED 1.8 V1", output.getvalue())
        self.assertNotIn("test-password", output.getvalue())
        self.assertEqual(self.port.sent[-1]["cmd"], "wifi")
