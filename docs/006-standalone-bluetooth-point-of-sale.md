# 006 — Standalone Bluetooth Point of Sale

**26 December 2026 · Live Waveshare ESP32-S3 pilot · OakGate Wallet 0.10 · Clear Brazil**

[Visitor overview](../website/milestone-006.md) · [Install the POS](../README.md#waveshare-pos) · [005 — QR Top-Ups](005-qr-top-ups-and-the-clear402-funding-gateway.md)

**A device can collect a payment and keep the credit itself.** A Waveshare
1.8-inch AMOLED terminal requested one Inference Credit. The payer selected
the request over Bluetooth and approved it in OakGate. The terminal claimed
a bearer token directly from Clear Brazil over Wi-Fi and saved it in flash.

## What the live test established

We installed [SmartThing 8e7a2fa](https://github.com/trbouma/smartthing/commit/8e7a2fa)
on a Waveshare V1 and [OakGate Wallet 0.10](https://github.com/trbouma/oakgate/commit/b95faa7)
on a Samsung Galaxy S23. The firmware upgrade preserved the recovery
partition checksum. Before payment the terminal could reach Clear Brazil
using its saved Wi-Fi settings. The payer reported completing the Bluetooth flow.

| Read-only check | Before payment | After payment |
| --- | ---: | ---: |
| One-credit tokens stored by the POS | 0 | 1 |
| Pending request | No | No |
| Wi-Fi connected | Yes | Yes |

The latest matching Clear Brazil request was created at **20:13:47 UTC**
for one unit of `cmu-008057f10479383f` (Inference Credits). Its state was
`CLAIMED`, with an incoming payment event and a sealed recovery record.
The timestamp records request creation. The mint does not tell us whether
the phone used Bluetooth or the camera.

The USB status command reports a count without exposing the tokens or quote
ID. The mint record and balance change agree, but we could not join them
by ID. The firmware commits and reads back the saved data before displaying
**Payment received**. We did not restart the board after this payment or
spend the receipt.

## Why Bluetooth

The complete QR request was difficult to scan on the small screen, even
at full width. Bluetooth Low Energy (BLE) lets a nearby phone read the same
request without focusing a camera. Both methods share one five-minute
quote, one payment review and one claim.

| Participant | Responsibility |
| --- | --- |
| Waveshare POS | Ask for a quote, show it, check its status and store the claimed token. |
| OakGate Wallet | Read the request, let the payer review it and send the approved payment. |
| Clear Brazil | Receive the payment through the mint’s inbox and return a recoverable token to the authorized claimant. |

Unlike the [CrowPanel top-up in 005](005-qr-top-ups-and-the-clear402-funding-gateway.md),
this dedicated build talks only to [Clear Brazil](https://brazil-mint.safebox.dev)
for payment services. It needs Wi-Fi. It runs without a companion computer,
a local Acorn wallet, a Nostr client or Clear402. The POS balance is separate
from the standard SmartThing allowance.

## From request to receipt

1. **Prepare.** Before calling `POST /v1/payment/quote`, the POS saves a
   retry key and a separate private claim secret. It sends a verifier for
   that secret and requests one credit. It saves the quote and checks the
   recipient, relay, amount, credit identity and reference before display.
2. **Present.** While the QR is active, the POS advertises a dedicated
   read-only BLE service. OakGate reconstructs the request from the public
   quote ID and a fixed Clear Brazil profile. The payer compares the eight
   characters on both screens. OakGate reads the request again and rejects
   a change or expiry before opening its normal review.
3. **Collect.** The POS checks `GET /v1/payment/quote/{quote}` over HTTPS,
   waiting five seconds between polls. Detection shows **In transit**.
   Once paid, the POS authenticates to `POST /v1/payment/claim`. If the
   reply is lost, the same claim can retrieve the same token.
4. **Save.** The POS validates the one-credit token and checks for duplicate
   proofs. It saves the receipt and clears the pending request together in
   the encrypted `brazilpos` namespace. A restart with a pending request
   resumes that request. If interrupted after approval, check the existing
   payment before asking the payer to do anything else.

### Bluetooth request format

The [BLE service](../include/pos_ble.h) uses UUID
`6bb36f70-2d45-464a-b3b7-33291d7bb970`. Its read characteristic ends in
`b971`. The [20-byte value](../include/pos_contract.h) contains a 16-byte
quote ID followed by a four-byte unsigned Unix expiry in network byte order.
The comparison code is the first eight hexadecimal characters of SHA-256
over the exact QR text. It helps distinguish nearby requests. It does not
authenticate the merchant or prove payment. Nearby readers can see the
request. Neither the claim secret nor a spendable token travels over BLE.

## Limits of the pilot

The [POS firmware](../src/pos.cpp) receives one Inference Credit per sale.
It stops at 32 receipts or earlier if storage is tight. It cannot export,
spend or cash out receipts. A bearer token gives its holder spending power,
so protect the board. Its encryption key is on the device and erasing the
partition can destroy the balance. Keep the terminal powered during recovery.

To inspect the count and pending status over USB without exporting funds,
run `poetry run python tools/pos.py` from the repository.
