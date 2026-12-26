# 003 — The Float: Autonomous Value Distribution by Funded Things

**23 December 2026 · Opt-in firmware and wallet pilot · CrowPanel Chatterbox as the first example**

[Visitor overview](../website/milestone-003.md) · [001 — Funded Things](001-funded-things.md) · [002 — Application Architecture](002-smartthing-application-architecture.md) · [Clear mint-assisted split](https://github.com/trbouma/clear/blob/main/docs/MINT-ASSISTED-TOKEN-SPLITTING.md)

## A till with a small supply of change

A shopkeeper starts the day with a float so the first customer can get
change. A Funded Thing could keep a few small bearer tokens for much the
same reason. It could give a visitor one credit immediately without
exposing its operating balance or waiting for the mint to make change.

The first use is a CrowPanel running Chatterbox. A sponsor
funds the display with Clear Brazil Inference Credits. Every time Pip or
Kit produces a new paid reply, the device may offer **one credit to one
nearby phone**. A visitor could use that credit to buy their own answer
from a service that accepts it.

The CrowPanel and OakGate Wallet 0.9 implementations are ready for a
physical pilot. The [setup guide](../README.md#optional-float-on-crowpanel)
covers both devices. Existing sessions keep their previous behaviour.

## Pilot implementation

A successful Chatterbox settlement saves the answer and change first.
The panel checks the Clear402 funding offer for a zero-fee split and journals
the exact active input with a separate random retry key. It verifies the
pinned mint, CMU, full keyset, amounts and disjoint proofs, then saves
both outputs together. Only after the reply is on screen can the visitor
open collection. The post-settlement purchase key identifies that turn.
A reboot can restore its outstanding offer. Only a new settlement can
prepare another one. A pending split requires an explicit retry within
24 hours. An unavailable capability skips preparation.

The encrypted version 4 session wraps the original payment journal.
Existing sessions retain their old encoding. One note at most sits outside
the operating pool. The sponsor sets a new budget and minimum active
balance through the loader. The amount is fixed at one credit. The minimum
applies to giveaways, while the ordinary conversation can run until empty.

The phone supplies a wallet-bound public ticket. Both screens show a
code derived from that ticket and the panel’s public key. Panel approval
saves the encrypted delivery, original recipient and reduced budget before
Bluetooth can return the envelope. A restart closes the radio session and
restarts the reading interval. A held note can only be delivered again to
that same ticket. OakGate verifies the envelope and redeems through Acorn.
Only a positive HTTPS receipt for that exact packet clears the hold.
A missed receipt leaves ordinary inference available and further giveaways
blocked. A top-up never replenishes the giveaway budget.

## Two uses of one allowance

With 123 credits in one token, a split for one gives **122 operating
credits and one float credit**. The device still holds 123. If it buys
a reply from the 122 and someone collects the separate credit, it ends
with 121. With no collection it keeps 122, including the one in the float.

A larger float could reduce the need to visit the mint between handoffs.
The following example starts with 123 credits already on the device,
possibly from several top-ups and consolidated change. Each Bluetooth
top-up is still limited to 100 credits.

| Event | Operating | Available float | Held for delivery | Device total |
| --- | ---: | ---: | ---: | ---: |
| Before preparation | 123 | 0 | 0 | 123 |
| Prepare ten separate one-credit tokens | 113 | 10 | 0 | 123 |
| Buy and display a reply | 112 | 10 | 0 | 122 |
| A phone starts collecting | 112 | 9 | 1 | 122 |
| OakGate confirms wallet credit | 112 | 9 | 0 | 121 |
| Buy the next reply, nobody collects | 111 | 9 | 0 | 120 |
| Refill to ten from operating funds | 110 | 10 | 0 | 120 |

The total includes a held token at face value until reconciled. Exclude it
from available funds immediately. The last row illustrates a manual refill.
An example automatic policy would refill at two remaining tokens, up to ten.
One ten-credit token cannot serve as ten independent handouts. For the
first pilot, prepare **one** one-credit token at a time. A larger float
requires repeated recoverable splits or a future batch operation and a
measured flash storage budget.

## What counts as a refresh?

Use a newly settled, durably saved and displayed reply as the event.
The ten-minute reading interval starts after display. Page turns, countdown
updates, screen refreshes, wake-ups, resumed sessions and retries of the
same purchase must never create another offer. A failed inference earns
no offer. The offer closes when the next reply replaces it or distribution
is stopped. An unclaimed token remains available for a later offer.
Missed offers never accumulate.

Distribution must be explicitly enabled by the owner with a per-turn amount,
a total giveaway budget and a minimum operating balance. Keep the feature
off by default. Pause stops new offers and turns. A top-up adds operating
funds without silently raising the giveaway budget. A missing float skips
the giveaway. It must never cause a second inference purchase. If the
operating balance runs out, preserve the float and stop paid turns.

## One credit, one handoff

1. **Prepare.** While online and idle, lock an eligible operating token.
   Persist the split intent and retry secret before calling Clear402 at
   `POST /v1/funding/split`. Clear402 forwards that key to Clear Brazil. Verify both outputs and checkpoint them together. Keep the float
   outside the active and reserve pool used by Clear402. Exclude every
   held or quarantined proof from consolidation, refills and recovery.
2. **Offer.** Bind one available token to the saved turn identifier.
   The screen shows **EXIT Collect 1**. A visitor chooses
   **Receive via Bluetooth** in OakGate. Serialize collection with purchases,
   incoming top-ups and other transfers. Only one phone may claim the slot.
3. **Match.** Show a short verification code on both screens. Require a
   local confirmation before releasing value. Bind the authenticated,
   encrypted transfer to the recipient session, mint, CMU, keyset, amount
   and transfer identifier. Never advertise bearer data.
4. **Hand over.** Persist the reservation and mark the turn as having
   released value *before* sending any token bytes. The phone durably
   records the token before acknowledging receipt and uses OakGate’s
   existing acceptance checks. Only a verified wallet credit completes
   the handoff. An acknowledgement of storage alone is insufficient.
5. **Reconcile.** Persist the outcome once, update the budget and remove
   the delivered token. A duplicate receipt or reboot cannot reopen the
   same offer. Keep a minimal record without bearer secrets or a public
   history of visitors.

### When the link breaks

Before any possible disclosure, a cancelled reservation can return to the
float. After possible disclosure, a timeout, crash or lost receipt leaves
the token unavailable. Recover the same transfer with the same recipient.
Never give it to a second phone or send a replacement automatically.
An unspent status check cannot rule out another copy. A spent status
alone cannot prove which wallet received the credit. Unresolved transfers
require reconciliation, even across app switches and restarts.

A prepared token can cross Bluetooth without a live mint connection.
The receiving phone needs connectivity to secure the notes in its wallet.
New Chatterbox replies still need Wi-Fi. Mint-assisted splitting also
requires trust in Clear402, which handles the bearer tokens, and in Clear
Brazil, which creates both outputs. The device owner
must accept physical loss and copying risks. One claim per turn limits
dispensing frequency. It does not establish one claim per person.

## Boundaries and pilot checks

| Component | Responsibility |
| --- | --- |
| Clear | Exchange existing notes for disjoint payment and change tokens of equal combined value. |
| SmartThing | Enforce the sponsor’s budget, schedule, storage limits and handoff state. |
| OakGate | Receive the token, secure the credit in the wallet and confirm the outcome. |
| Clear402 | Charge for inference and return change independently of the giveaway. |

Start with disposable credits and one token. Test a collected turn, an
unclaimed turn, two competing phones, a copied token, zero funds, a paused
device and a failed reply. Interrupt power before and after each durable
write, including loss of the wallet receipt. Replay each request and check
that every proof belongs to at most one spendable pool. Confirm that
paging, a Bluetooth top-up, an app switch and a restart cannot cause a
duplicate handout. Regress existing Waveshare and CrowPanel payments with
distribution disabled before enabling a pilot.
