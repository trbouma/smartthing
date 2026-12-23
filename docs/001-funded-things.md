# 001 — Funded Things

**22 December 2026 · Working prototype · Waveshare ESP32-S3 Touch AMOLED 1.8**

[Visitor overview](../website/milestone-001.md) · [Build and recovery guide](../README.md) · [Clear402 walletless funded agents](https://trbouma.github.io/clear402/milestone-006/)

## The principle

**A device can possess purchasing power simply by holding a token.**

A Cashu bearer token gives its holder the ability to spend the value it
represents wherever that token is accepted. SmartThing uses this property
to buy an answer without running a wallet on the ESP32. The device presents
the token to Clear402, checks the receipt and saves any change as a new
token. That change can fund the next purchase.

## The milestone

A person can give a pocket display a finite budget for AI requests over
Bluetooth and walk away with their phone. The display can spend that
budget over Wi-Fi without a model-provider account or API key of its own.

## Delegated spending and funded spending

With **delegated spending**, a device could hold permission to charge
the owner’s account for each new fact, subject to a cap the owner can
change or revoke. SmartThing demonstrates **funded spending**. OakGate
transfers a finite allowance. The ESP32 holds the tokens and has no
permission to withdraw more from the owner’s wallet.

Hourly Trivia makes the distinction visible. The timer can decide *when*
to buy a fact. It cannot decide *how much more to take from the owner*.
At one credit per fact, ten credits cover at most ten purchases, including
manual requests, until someone adds funds. A top-up is a separate transfer.

The exposure includes all spendable tokens on the device, both active
and in reserve. Someone who obtains them could spend the remaining value.
Stopping future top-ups cannot recall a bearer token already handed over.
An automatic refill from the owner’s account would introduce a separate
spending permission and change that boundary.

[Clear402 004 — Funded Agents and Pay-Per-Use Services](https://trbouma.github.io/clear402/milestone-004/)
explains how the same choice applies to software agents.

## What we demonstrated

| Evidence | Scope |
| --- | --- |
| Live prototype | A Waveshare device used prepaid Inference Credits to obtain LLM responses through Clear402 over Wi-Fi, retained change for subsequent requests and accepted a nearby OakGate Android top-up over Bluetooth. |
| Implemented and tested in software | Active and reserve token selection, combined payments with one change token, interrupted purchase recovery, balance accounting and display controls. See [the integration commit](https://github.com/trbouma/smartthing/commit/34607435e3bb94dd0216d04f926a22a092b49080). |
| Pending hardware checks | The CrowPanel 5.79-inch E-Paper application and diagnostic build compile. Confirm the display, buttons and offer check on the physical board before loading value. |

The live demonstration establishes the purchase and refill loop. It does
not establish battery life, production security, large-scale reliability
or the accuracy of generated answers.

## Prepaid Intelligence

**Funded Things** describes how a device holds and spends value.
**Prepaid Intelligence** is a way to sell a device with its first
allowance included in the purchase price.

Consider a question box sold with 100 Inference Credits. After Wi-Fi
setup, the owner could check the balance and buy a first answer without
opening a model-provider account. At one credit per answer, the allowance
covers 100 answers. Each purchase draws on that balance, including any
scheduled purchases the owner enables.

When the next answer costs more than the remaining balance, the box
should pause purchases, keep the last answer visible and offer a top-up.
The owner could send another token from OakGate over Bluetooth. The
device would have no permission to bill the owner automatically.

SmartThing has demonstrated purchases, change and local top-ups. A retail
pilot would also need to protect the initial token until handover, let
the buyer verify the opening balance and explain prices, service
availability and how to replenish credits.

## One purchase, end to end

1. A treasury authorizes Inference Credits at [Clear Brazil](https://brazil-mint.safebox.dev/v1/info).
   OakGate issues a Cashu bearer token from the funder's existing balance.
2. During a local transfer, the sender compares the pairing code and both
   parties check the amount and receipt. The device saves the token. An
   empty device uses it immediately as its active balance. Otherwise it
   enters the reserve queue.
3. SmartThing checks the [Clear402 offer](https://compute.safebox.dev/api/terms?route=inference-mistral)
   against the [pinned contract](../include/contract.h). The pilot expects
   one Inference Credit from the specified mint, unit and keyset for Mistral
   Small 3.2 through OpenRouter. Another credit from the same mint is not interchangeable.
4. The device presents the selected token or tokens to Clear402. The service
   handles the upstream credentials. The device has no model-provider key.
5. SmartThing checks the settled receipt and verifies the expected asset,
   change amount and token structure. With two credits tendered, one buys
   the response and one comes back as a replacement token. With one credit
   tendered, there is no change. These figures illustrate the arithmetic.
6. The device saves the new state before continuing. It removes only the
   submitted reserves. When no spendable budget remains, purchases stop.

### Recovery and limits

Standalone mode keeps the pending operation and latest state on the board.
Tethered mode uses an encrypted journal on the Mac. On interruption, use
the existing receipt or resume the same purchase. A missing response is
not evidence that no payment took place. An unresolved payment pauses
automatic purchases. Never spend a copied token or restore an older balance.

Each Bluetooth top-up or new USB load accepts up to 100 Inference Credits.
A standalone purchase can combine the active token and up to eight reserves
within 1,000 credits and 8,192 header bytes, subject to lower service limits.
The [selection logic](../include/tender.h) leaves reserves that do not fit
for later. These limits govern individual transfers and purchases. The
device’s allowance includes the value left in reserve.

### Trust boundaries

- A Bluetooth receipt confirms local storage. Only the mint can establish
  whether the proofs are spendable. Clear402 is trusted to return fresh change.
- Standalone startup needs no passphrase. The local encryption key resides
  alongside the encrypted data in flash. Physical access can expose credits
  and Wi-Fi credentials. Keep the test budget small.
- Prompts leave the device. The service operator maintains upstream access
  and may incur costs. Accountless use on the device does not guarantee anonymity.
- Hourly Trivia is opt-in. Each scheduled fact costs one credit, up to 24
  automatic purchases a day. Manual purchases are additional.

## Next experiment

Give someone a small prepaid device and observe whether they can identify
the price, distinguish a free page turn from a purchase, see the remaining
budget and refill it without assistance. Measure battery life and recovery
after interrupted Wi-Fi separately. A classroom display or a field sensor
would be a new application of the pattern, not a result of this pilot.
