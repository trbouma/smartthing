import json
import unittest
from unittest.mock import MagicMock, patch

from tools import recover


class RecoveryTests(unittest.TestCase):
    def setUp(self):
        self.port = MagicMock()
        self.balance = b"ACTIVE 86 RESERVE 48 COUNT 2"
        self.plan = b"RECOVERY keep 118 quarantine 16 mask 2 " + b"a"*64

    def run_review(self, replies, apply=True, answer="yes"):
        self.port.readline.side_effect = [self.balance, *replies]
        with patch("builtins.input", return_value=answer):
            return recover.review(self.port, b"DISPLAY V1", apply)

    def test_read_only_and_cancel(self):
        self.assertIsNone(self.run_review([self.plan], False))
        with self.assertRaises(SystemExit):
            self.run_review([self.plan], answer="no")
        for call in self.port.write.call_args_list:
            self.assertNotIn(b"recover_apply", call.args[0])

    def test_bad_totals_mask_and_unresolved(self):
        for reply in (self.plan.replace(b"118", b"119"), self.plan.replace(b"mask 2", b"mask 7"),
                      b"RECOVERY unresolved", b"RECOVERY locked"):
            with self.assertRaises(SystemExit):
                self.run_review([reply])
        self.assertEqual(self.port.write.call_count, 8)

    def test_nonce_and_changed_result(self):
        self.assertEqual(self.run_review([self.plan, b"RECOVERY saved"]), 118)
        self.assertEqual(json.loads(self.port.write.call_args.args[0]),
                         {"cmd":"recover_apply", "nonce":"a"*64})
        with self.assertRaises(SystemExit):
            self.run_review([self.plan, b"RECOVERY changed"])

    def test_verify_actual_total(self):
        self.port.readline.side_effect = [b"ACTIVE 86 RESERVE 32 COUNT 1", self.balance]
        recover.verify_total(self.port, b"DISPLAY V1", 118)
        with self.assertRaises(SystemExit):
            recover.verify_total(self.port, b"DISPLAY V1", 118)
