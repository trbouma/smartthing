# 007 — Ephemeral API Keys for Funded Things

**Architecture proposal · SmartThing firmware integration pending**

[Visitor overview](../website/milestone-007.md) · [001 — Funded Things](001-funded-things.md) · [Clear402 029 — Ecash-Backed Ephemeral API Sessions](https://github.com/trbouma/clear402/blob/main/docs/029-ecash-backed-ephemeral-api-sessions.md)

## Architectural principle

**Delegate consumption authority without delegating the ability to recirculate purchasing power.**

The owner authorizes the device to buy eligible services. Only the holder
of the Recovery Key can close the session and turn its remaining balance
back into a transferable Credit Key. After each purchase, Clear402 keeps
the change in the session. The device receives the answer and can check
the balance without ever receiving the underlying bearer token.

A CrowPanel running Chatterbox can keep buying replies while its owner is
away. What happens if the owner loses the display? With a prepaid Clear402
session, the owner could stop future purchases and collect the remainder
without reaching the device.

## Where the credits live

Today SmartThing holds bearer tokens locally, pays Clear402 and stores
change for the next purchase. [005](005-qr-top-ups-and-the-clear402-funding-gateway.md)
documents the live CrowPanel top-up. This proposal adds an alternative
for ordinary inference. Clear402 would hold the credits and settle each
purchase against a dedicated device session. The ESP32 would keep a
spending credential and a checkpoint for an unfinished request.

Clear402 has demonstrated session spending and refunds with Goose.
The ESP32 provisioning, inference and recovery flow below still needs a
device trial. Existing firmware and balances stay as they are.

## Two independent credentials

| Authority | Session API Key (`sk-…`) on the device | Recovery Key (`rk-…`) held by the owner |
| --- | :---: | :---: |
| Discover compatible models and purchase inference | Yes | No |
| Inspect available and reserved credits | Yes | Yes |
| Start or resume a same-credit top-up | Yes | Yes |
| Reconcile an interrupted settlement through the recovery endpoint | No | Yes |
| Close the session and withdraw remaining credits | No | Yes |

A **Credit Key** is the transferable bearer value used to fund a session
or returned as change at closure. Neither session credential is itself a
Credit Key. A Recovery Key cannot reproduce a lost Session API Key.

Use one session per device so closing one allowance leaves the others
available. Each session accepts one credit identity. Multiple compatible
models may draw on that balance at different rates. Ephemeral refers here
to the lifetime of the funded session. Depletion alone does not close it.
An owner can replenish an empty session or permanently close it.

## Proposed device lifecycle

1. **Provision.** The owner creates a Clear402 session and funds it with
   a Credit Key or an OakGate QR payment. Save the Recovery Key privately
   before funding. Provision only the Session API Key on the ESP32. Keep
   both credentials out of logs, public QR codes and firmware images.
2. **Check.** Over authenticated HTTPS to `compute.safebox.dev`, read
   `GET /v1/session/balance` and `GET /v1/models`. Display available and
   reserved amounts separately. If no suitable offer exists, pause the
   app without changing the balance or choosing an unapproved model.
3. **Buy.** Save the request and its idempotency key before sending
   `POST /v1/chat/completions`. Clear402 settles the answer and keeps
   change in the session. Refresh the balance after settlement. The
   device can reuse the spending key for its next scheduled turn.
4. **Handle interruption.** After a reset or lost response, retry only
   the saved request with the same identifier. Pause new purchases while
   the outcome is uncertain. The owner can use `POST /v1/session/recover`
   to reconcile settlement. Recovery does not generate a second answer.
5. **Replenish.** Either credential can initiate `POST /v1/session/topup`.
   Show only the payment request on the display. The payer approves it
   in OakGate. Confirm the updated balance before resuming automatic work.
6. **Retire or replace.** The owner calls `POST /v1/session/close` with
   the Recovery Key. Closing stops further spending. An already reserved
   call may still settle. Wait for settlement and repeat close to collect
   the final refund. If delivery fails, repeating close retrieves the same
   Credit Key. Redeem it once or use it to fund a new session.

## What the owner can recover

Suppose the device starts with 1,000 credits and spends 300. If idle at
closure, it returns 700. If a call is in flight and ultimately costs
another 20, the refund is 680. A temporary display of zero available while
funds are reserved does not establish that the allowance was spent.

**A spending key can exhaust the allowance.** A
per-call limit cannot prevent repeated calls. After a suspected leak,
close the session promptly and give the replacement device a new key.
Keep the allowance small enough to lose. Anyone with the Recovery Key
can collect the remainder. Losing that key removes the owner's means of
withdrawal through this protocol.

## What a copied device key exposes

Suppose someone copies the spending key while 700 credits remain. They
could spend all 700 on eligible services, share the key or resell access.
They could also spend subsequent top-ups while the key remains active.
They cannot use that key alone to withdraw 700 credits into a wallet,
split them into gifts or move them to a different session.

This separation depends on keeping the Recovery Key and any transferable
Credit Keys off the device. A manufacturer can provision a display with
access to prepaid services while leaving withdrawal authority with the
owner. If the spending key leaks, close the compromised session before
funding its replacement.

## Choosing the funding method

Session funding reduces on-device token handling and makes remote closure
possible. It introduces reliance on Clear402 to safeguard funds, maintain
its settlement journal and make refunds available. A gateway outage can
delay both spending and recovery.

Keep direct bearer payments for uses that require a device to hand value
to someone else. [The Float](003-the-float.md) distributes credits and
the [standalone POS](006-standalone-bluetooth-point-of-sale.md) sweeps
local receipts. A spending key alone cannot perform either transfer.

## First device trial

Start with a dedicated test session and one manual Chatterbox turn. Verify
the charge against the balance, then interrupt a response and restart the
board. Confirm a single settlement, a successful top-up after depletion
and rejection of withdrawal with the device key. Verify that the rejected
request leaves the balance unchanged and that neither the balance response
nor a successful inference response contains a transferable Credit Key. Finally power off the
board, close from the owner's client and redeem the refund once. Check
that the old spending key fails and that the original allowance plus
top-ups equals settled charges plus the refund.
