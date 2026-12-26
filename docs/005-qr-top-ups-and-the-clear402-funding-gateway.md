# 005 — QR Top-Ups and the Clear402 Funding Gateway

**26 December 2026 · Live CrowPanel pilot · Clear Brazil Inference Credits**

[Visitor overview](../website/milestone-005.md) · [001 — Funded Things](001-funded-things.md) · [004 — Ambient and On-Demand Intelligence](004-ambient-and-on-demand-intelligence.md) · [Clear402 funding API](https://trbouma.github.io/clear402/api-reference/funding/)

A funded device can ask for its own next credit. In this pilot, a CrowPanel
running Daily Mix displayed a payment request. A person scanned it with
OakGate and approved one credit. The board collected a bearer token over
Wi-Fi and resumed its schedule. The phone could leave as soon as it paid.

## Evidence from the live test

We upgraded a funded 5.79-inch CrowPanel to [firmware e13360f](https://github.com/trbouma/smartthing/commit/e13360f2581d88d12c39942861855d7c8c0afdd9).
The installer verified that the recovery partition checksum was unchanged
before restarting. We read the following balances over USB without
exporting the tokens.

| Checkpoint | Active credits | Reserve credits | Reserve tokens | Total |
| --- | ---: | ---: | ---: | ---: |
| Before the upgrade | 61 | 1 | 1 | 62 |
| After the upgrade | 61 | 1 | 1 | 62 |
| After the OakGate payment and automatic restart | 61 | 2 | 2 | 63 |

**The extra credit survived a restart.** Wi-Fi reconnected, the clock
synchronized and Daily Mix advanced from position 56 to 57. The ten-minute
interval and daily collection setting were intact. The board reported
that it was ready for another top-up.

The payment funded the device. It bought no inference. The board kept the
new token separate from its active token. A later purchase can combine
eligible reserves and receive a single change token within the provider's
limits. This test ended before that purchase.

## How the board collects a payment

1. **Check the offer.** The [funding client](../include/funding.h) uses
   the same fixed HTTPS origin as inference, `https://compute.safebox.dev`.
   The [QR contract](../include/qr_contract.h) checks the advertised paths,
   credit identity, receiver, relay and zero fee. The board needs room to
   save the result and must have no conflicting payment.
2. **Create a request.** The board generates separate creation and claim
   retry keys and a private claim credential. It sends the credential's
   hash and the one-credit terms to `POST /v1/funding/quote`. Clear402
   requests a quote from Clear Brazil. The board checks the returned
   single-use payment request against the expected recipient and quote ID.
3. **Save before displaying.** The [QR flow](../include/qr_funding.h)
   displays the payment request only after the private recovery state is
   saved in [encrypted session envelope 7](../include/session_envelope.h).
   The public QR lets OakGate pay. The private credential authorizes the
   board to collect the result.
4. **Wait for settlement.** OakGate sends the payment to Clear Brazil's
   receiver. The board polls `GET /v1/funding/quote/{quote}` with its
   credential at least five seconds apart. A detected payment is still
   in transit. Scheduled purchases and other top-ups wait.
5. **Claim once.** The board calls `POST /v1/funding/claim` using the
   saved credential and claim retry key. It checks the returned amount,
   credit identity and proof uniqueness. One authenticated storage write
   saves the token and removes the pending claim. The board then restarts.
   An empty device uses the credit as its active token. A funded device
   adds it to reserves. Neither changes the Float giveaway budget.

If the board loses power, it resumes the saved request. An uncertain claim
uses the same key. **Do not pay a second time.** Hiding the code leaves
the request active. An expired unpaid request adds nothing. Keep the saved
state through any unresolved payment and avoid firmware downgrades.

## What moved behind Clear402

| Operation | Device behaviour |
| --- | --- |
| [The Float](003-the-float.md) | The CrowPanel requests a one-credit split through `POST /v1/funding/split`. It saves both outputs together and keeps the original input locked on an uncertain result. |
| [Proof recovery](../include/recovery.h) | Both boards send public proof IDs to `POST /v1/funding/checkstate`. Above 128 IDs, they repeat the full set of pages and require matching results. Incomplete, pending or conflicting states block quarantine. |
| Inference and change | Existing Clear402 purchase and recovery routes continue to handle inference. The device stores verified change without an extra refresh. |
| Bluetooth | Local transfers still work. The CrowPanel checks outbound delivery with OakGate using a ticket and packet digest. |

A separate rehearsal with disposable credits tested upgrade recovery.
A direct mint split of eight credits produced one and seven. Replaying
the original input and retry key through Clear402 returned the identical
outputs. The original 24-hour recovery window still applies.

## Trust and scope

The firmware checks the mint URL, unit and full keyset as credit identifiers.
It never uses a token to choose a server. Clear402 handles the mint
connection. The device needs neither a Nostr inbox nor an inference
provider API key. Clear402 and Clear can see bearer tokens during assisted
operations and can associate proof IDs submitted together. Anyone who
copies an unspent bearer token may be able to spend it.

The one-credit QR option is a CrowPanel pilot. Bluetooth remains available
on both boards. The live test covered OakGate funding and restart, while
the split recovery rehearsal used isolated funds.

[Run the QR top-up](../README.md#one-credit-qr-top-up-on-crowpanel-prototype) · [Application architecture](002-smartthing-application-architecture.md)
