import base64
import unittest

import cbor2

from tools.load import KEYSET, MINT, UNIT, valid_token


def example(**changes):
    proof = {"a": 1, "s": "disposable", "c": b"\x02" + b"x"*32}
    proof.update(changes.pop("proof",{}))
    data = {"m":MINT, "u":UNIT, "t":[{"i":KEYSET, "p":[proof]}]}
    data.update(changes)
    return "cashuB" + base64.urlsafe_b64encode(cbor2.dumps(data)).decode().rstrip("=")


class TestLoader(unittest.TestCase):
    def test_one_inference_credit(self):
        self.assertTrue(valid_token(example()))

    def test_wrong_asset_or_amount(self):
        for changes in (dict(m="https://other.example"),dict(u="sat"),
                        dict(t=[{"i":bytes(33),"p":[]}]),dict(proof={"a":2}),
                        dict(proof={"a":True}),dict(proof={"w":"condition"}),
                        dict(proof={"s":"[locked]"})):
            self.assertFalse(valid_token(example(**changes)))

    def test_malformed(self):
        for token in ("cashuB","cashuBbroken", "cashuAxyz",example()+"\n",example()+"----",
                      "cashuB"+"A"*2049, "cashuB_w"):
            self.assertFalse(valid_token(token))
