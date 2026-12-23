"""Generate only synthetic CashuB fixtures for the firmware reader."""

import base64

import cbor2
from test_loader import TestBudget, example

for amount in range(1, 1001):
    token = TestBudget.bundle([1 << bit for bit in range(10) if amount & (1 << bit)])
    print(amount, base64.urlsafe_b64decode(token[6:] + "===").hex())
for invalid in (1001, 1024):
    token = TestBudget.bundle([1 << bit for bit in range(11) if invalid & (1 << bit)])
    print(-invalid, base64.urlsafe_b64decode(token[6:] + "===").hex())
for token in (
    example(m="https://other.example"),
    example(u="sat"),
    example(proof={"w": "locked"}),
    example(proof={"s": "[locked]"}),
    example(proof={"c": b"bad"}),
):
    print(-1, base64.urlsafe_b64decode(token[6:] + "===").hex())
print(
    -2, base64.urlsafe_b64decode(TestBudget.bundle([1, 1], same=True)[6:] + "===").hex()
)
v = cbor2.loads(base64.urlsafe_b64decode(example()[6:] + "==="))
v["t"][0]["p"][0]["d"] = {"s": bytes(32), "e": bytes(32), "r": bytes(32)}
print(1, cbor2.dumps(v).hex())
v["t"][0]["i"] = bytes(33)
print(-1, cbor2.dumps(v).hex())
