# 006 — Standalone Bluetooth Point of Sale

**26 December 2026 · Live Waveshare ESP32-S3 pilot · OakGate Wallet 0.10 and 0.11 · Clear Brazil**

[Visitor overview](../website/milestone-006.md) · [Install the POS](../README.md#waveshare-pos) · [005 — QR Top-Ups](005-qr-top-ups-and-the-clear402-funding-gateway.md)

**A terminal can collect credits one sale at a time and transfer the
day’s proceeds to a wallet in one operation.** We demonstrated this on a
1.8-inch Waveshare AMOLED terminal. It held two one-credit receipts across
a firmware upgrade, swept both to OakGate over Bluetooth and returned to
zero with no payment pending.

## Live results

| Checkpoint | Evidence |
| --- | --- |
| First verified sale | The POS count rose from 0 to 1. Clear Brazil recorded a claimed one-credit request. |
| Local storage | The POS reported 2 credits before and after installing the sweep firmware. Its recovery partition checksum was unchanged. |
| Wallet collection | OakGate recorded a completed 2-credit collection with no other collection pending for the wallet. |
| Mint settlement | Clear Brazil spent two 1-credit proofs and signed one 2-credit replacement. The full value reached the wallet. |
| Final device check | The Waveshare reported 0 stored credits, no pending request and Wi-Fi connected. |

### Collection with Wallet 0.10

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
**Payment received**. The later upgrade provided a separate check that
the accumulated balance survived a restart.

### Sweep with Wallet 0.11

We upgraded the same terminal to [SmartThing 698faa1](https://github.com/trbouma/smartthing/commit/698faa1)
and the Samsung to [OakGate Wallet 0.11](https://github.com/trbouma/oakgate/commit/45b8e4d).
The operator used **Sweep Credits** to send the entire balance in one
Bluetooth session. We checked three independent records on 26 December 2026.

- **OakGate on Beelink.** The collection ticket opened at **20:46:49 UTC**.
  The completed receipt recorded two Inference Credits and a delivery
  digest. OakGate retained neither the private ticket key nor the encrypted
  packet in the completed receipt.
- **Clear Brazil.** At **20:47:11 UTC**, the mint logged one swap for two
  Inference Credits. It marked two one-credit inputs spent and signed one
  two-credit output. The difference was **zero credits in fees**.
- **Waveshare.** A subsequent read-only USB check returned **0 stored
  credits** and **no pending request**. The POS was connected to Wi-Fi.

The 22 seconds between ticket creation and the swap include operator
interaction. They do not measure Bluetooth transfer speed. The checks
agree on amount and sequence. They do not establish a shared transaction
identifier across the terminal, wallet and mint.

## Why Bluetooth

The complete QR request was difficult to scan on the small screen, even
at full width. Bluetooth Low Energy (BLE) lets a nearby phone read the same
request without focusing a camera. Both methods share one five-minute
quote, one payment review and one claim.

| Participant | Responsibility |
| --- | --- |
| Waveshare POS | Collect and store each token, then release the batch to the selected wallet and check its proof states. |
| OakGate Wallet | Authorize the payer’s transfer at checkout. On collection, validate and redeem the operator’s batch. |
| Clear Brazil | Handle payment requests, issue claim receipts, swap the collected proofs and report their status. |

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
request. The checkout service exposes only public request data.
The separate sweep service carries encrypted bearer tokens.

## From saved receipts to a wallet balance

1. **Check the till.** With no sale pending, the operator selects
   [Sweep Credits](../README.md#sweep-credits-to-oakgate). The POS derives
   public proof IDs locally and sends them to Clear Brazil’s
   `POST /v1/checkstate`. Every saved proof must be unspent to begin.
2. **Select the recipient.** OakGate supplies a collection ticket and
   public key. The operator compares the amount and the **16-character**
   code on both screens. The [sweep firmware](../include/pos_sweep.h)
   saves a binding to that ticket before releasing the encrypted batch.
   New sales pause while the batch is reserved.
3. **Redeem together.** Android reassembles the encrypted frames. The
   [OakGate receiver](https://github.com/trbouma/oakgate/blob/45b8e4d/app/float_receive.py)
   validates the mint, credit unit, keyset and one-credit denomination of
   every receipt. It rejects duplicate proofs and passes the batch to
   Acorn for a single recoverable swap.
4. **Reconcile.** The POS clears its saved receipts only when the mint
   returns the complete expected set of IDs, each marked `SPENT`. This
   proves the originals can no longer be spent. OakGate’s completed
   receipt confirms the wallet deposit. Bluetooth delivery alone proves neither.

If interrupted, reopen **Receive via Bluetooth** in the same wallet.
The phone may already have the encrypted delivery. The POS retains the
reservation across a restart. Use **Check mint** to check settlement or
**Resume Sweep** with the original ticket if another transfer is needed.
Mixed, missing or pending results leave the receipts in place. Preserve
both devices if the original ticket is lost or the balances disagree.

## Limits of the pilot

The [POS firmware](../src/pos.cpp) accepts one Inference Credit per sale
and holds up to 32 receipts, subject to storage space. The live sweep
covered two credits. Sweeping moves the entire balance to OakGate.
There is no partial withdrawal or fiat cash-out.

Keep the terminal in the operator’s possession. Anyone holding it can
initiate a sweep to a compatible wallet. The comparison code helps select
the intended phone. There is no operator PIN or permanent wallet pairing.
The encryption key lives on the device and erasing the partition can
destroy the credits.

To inspect the count and pending status over USB without exporting funds,
run `poetry run python tools/pos.py` from the repository.
