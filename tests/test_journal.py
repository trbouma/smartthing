import io
import json
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

import test_loader

from tools.journal import Journal
from tools.load import supervise, token_amount


def token(n):
    return (
        test_loader.TestBudget.bundle([1 << bit for bit in range(7) if n & (1 << bit)])
        if n
        else ""
    )


class Board:
    """Simulate taps and USB frames, without a mint, device or API calls."""

    def __init__(self, journal):
        self.journal = journal
        self.out = bytearray()
        self.phase = "prepare"
        self.keys = set()

    def readline(self, size):
        s = self.journal.state
        if self.phase == "prepare":
            event = {"event": "prepare", "quote": "a" * 64 if s["amount"] > 1 else ""}
        elif self.phase == "save":
            event = {"event": "save"}
        else:
            event = {
                "event": "result",
                "key": s["key"],
                "token": token(s["amount"] - 1),
                "answer": f"Cause number {s['turn'] + 1}",
            }
        return json.dumps(event).encode() + b"\n"

    def write(self, part):
        self.out.extend(part)
        if self.out.endswith(b"\n"):
            reply = json.loads(self.out)
            self.out.clear()
            assert reply["key"] == self.journal.state["key"]
            if self.phase == "prepare":
                assert reply["cmd"] == "proceed" and reply["key"] not in self.keys
                self.keys.add(reply["key"])
                self.phase = "save"
            elif self.phase == "save":
                assert reply["cmd"] == "accept"
                self.phase = "result"
            else:
                assert reply["cmd"] == "saved"
                assert reply["question"].endswith(f"Cause number {len(self.keys)}")
                self.phase = "prepare"
        return len(part)


class TestRecovery(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = Path(folder.name) / "budget"
        self.j = Journal(self.path, "private test passphrase", False)
        self.addCleanup(self.j.lock.close)
        self.j.start(token(100), 100, "Why is the sky blue?")

    def test_haiku_chain(self):
        self.j.start(token(2), 2, "Snow", "haiku")
        poem = (
            "Snow on the window\nA sparrow shakes off the cold\nDawn spills on the sill"
        )
        key = self.j.state["key"]
        self.j.prepare(key, "a" * 64)
        self.j.settle({"key": key, "token": token(1), "answer": poem}, token_amount)
        self.assertEqual(self.j.state["answer"], poem)
        self.assertEqual(self.j.state["question"], poem.replace("\n", " "))
        key = self.j.state["key"]
        self.j.prepare(key, "")
        self.j.lock.close()
        j = Journal(self.path, "private test passphrase", True)
        self.addCleanup(j.lock.close)
        self.assertEqual(j.state["mode"], "haiku")
        j.settle({"key": key, "token": "", "answer": poem}, token_amount)
        self.assertEqual((j.state["amount"], j.state["token"]), (0, ""))

    def test_legacy_why(self):
        self.j.state.pop("mode")
        key = self.j.state["key"]
        self.j.prepare(key, "a" * 64)
        self.j.settle(
            {"key": key, "token": token(99), "answer": "Light scatters."}, token_amount
        )
        self.assertEqual(
            self.j.state["question"],
            "Why is this so? Explain the underlying cause of: Light scatters.",
        )

    def test_trivia_recovery(self):
        self.j.start(token(2), 2, "space", "trivia")
        key = self.j.state["key"]
        self.j.prepare(key, "a" * 64)
        self.j.lock.close()
        j = Journal(self.path, "private test passphrase", True)
        self.addCleanup(j.lock.close)
        self.assertEqual(j.state["question"], "space")
        j.settle({"key": key, "token": token(1), "answer": "A fact."}, token_amount)
        self.assertEqual((j.state["mode"], j.state["amount"]), ("trivia", 1))
        self.assertNotIn(j.state["question"], ("space", "A fact."))

    def test_full_loop(self):
        board = Board(self.j)
        output = io.StringIO()
        with redirect_stdout(output), patch("tools.load.time.sleep"):
            supervise(board, self.j)
        self.assertEqual(len(board.keys), 100)
        self.assertEqual(self.j.state["amount"], 0)
        self.assertEqual(self.j.state["token"], "")
        self.assertNotIn("cashuB", output.getvalue())
        with self.assertRaises(ValueError):
            self.j.prepare(self.j.state["key"], "")

    def test_interruption_and_invalid_change(self):
        key = self.j.state["key"]
        self.j.prepare(key, "a" * 64)
        old = self.path.read_bytes()
        self.assertNotIn(b"cashuB", old)
        self.assertNotIn(key.encode(), old)
        self.assertNotIn(b"sky blue", old)
        self.assertEqual(self.path.stat().st_mode & 0o777, 0o600)
        with self.assertRaises(SystemExit):
            Journal(self.path, "private test passphrase", True)
        self.j.lock.close()
        for password, resume in [
            ("wrong password", True),
            ("private test passphrase", False),
        ]:
            with self.assertRaises(SystemExit):
                Journal(self.path, password, resume)
        recovered = Journal(self.path, "private test passphrase", True)
        self.addCleanup(recovered.lock.close)
        self.assertEqual(recovered.state, self.j.state)
        with self.assertRaises(ValueError):
            recovered.prepare(key, "b" * 64)
        for n in [0, 98, 100]:
            with self.assertRaises(ValueError):
                recovered.settle(
                    {"key": key, "token": token(n), "answer": "example"}, token_amount
                )
        self.assertEqual(old, self.path.read_bytes())
        event = {"key": key, "token": token(99), "answer": "Light scatters."}
        recovered.settle(event, token_amount)
        with self.assertRaises(ValueError):
            recovered.settle(event, token_amount)
        recovered.lock.close()
        again = Journal(self.path, "private test passphrase", True)
        self.addCleanup(again.lock.close)
        self.assertEqual(again.state["amount"], 99)
        self.assertNotEqual(again.state["key"], key)
        self.assertTrue(again.state["question"].endswith("Light scatters."))

    def test_device_handoff_prevents_stale_reuse(self):
        slot = "e" * 64
        self.j.prepare(self.j.state["key"], "c" * 64)
        self.j.handoff(slot)
        with self.assertRaises(ValueError):
            self.j.prepare(self.j.state["key"], "c" * 64)
        self.j.lock.close()
        for other in (None, "f" * 64):
            with self.assertRaises(SystemExit):
                Journal(self.path, "private test passphrase", True, device_slot=other)
        retry = Journal(self.path, "private test passphrase", True, device_slot=slot)
        self.addCleanup(retry.lock.close)
        self.assertEqual(retry.state["token"], token(100))
        self.assertEqual(retry.state["quote"], "c" * 64)
        self.assertEqual(retry.state["key"], self.j.state["key"])
