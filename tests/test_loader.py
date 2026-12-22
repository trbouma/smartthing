import base64
import unittest

import cbor2

from tools.load import KEYSET, MINT, UNIT, valid_token


def example(**changes):
    proof = {"a": 1, "s": "disposable", "c": b"\x02" + b"x" * 32}
    proof.update(changes.pop("proof", {}))
    data = {"m": MINT, "u": UNIT, "t": [{"i": KEYSET, "p": [proof]}]}
    data.update(changes)
    return "cashuB" + base64.urlsafe_b64encode(cbor2.dumps(data)).decode().rstrip("=")


class TestLoader(unittest.TestCase):
    def test_one_inference_credit(self):
        self.assertTrue(valid_token(example()))

    def test_wrong_asset_or_amount(self):
        for changes in (
            {"m": "https://other.example"},
            {"u": "sat"},
            {"t": [{"i": bytes(33), "p": []}]},
            {"proof": {"a": 2}},
            {"proof": {"a": True}},
            {"proof": {"w": "condition"}},
            {"proof": {"s": "[locked]"}},
        ):
            self.assertFalse(valid_token(example(**changes)))

    def test_malformed(self):
        for token in (
            "cashuB",
            "cashuBbroken",
            "cashuAxyz",
            example() + "\n",
            example() + "----",
            "cashuB" + "A" * 2049,
            "cashuB_w",
        ):
            self.assertFalse(valid_token(token))


class TestBudget(unittest.TestCase):
    @staticmethod
    def bundle(values, same=False):
        proofs = [
            {"a": v, "s": "same" if same else str(i), "c": b"\x02" + bytes(32)}
            for i, v in enumerate(values)
        ]
        return example(t=[{"i": KEYSET, "p": proofs}])

    def test_why_loop(self):
        from tools.load import token_amount

        for n in range(1, 101):
            token = self.bundle([1 << bit for bit in range(7) if n & (1 << bit)])
            self.assertEqual(token_amount(token), n)
        for bad in ([64, 32, 4, 1], [3], [0], [-1], [True], []):
            self.assertEqual(token_amount(self.bundle(bad)), 0)
        self.assertEqual(token_amount(self.bundle([64, 32, 4], same=True)), 0)
