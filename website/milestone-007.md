---
title: Ephemeral API Keys for Funded Things
description: See how a display could buy AI replies while its owner keeps a separate key to stop spending and reclaim unused credits.
---

# 007 — Ephemeral API Keys for Funded Things

**If you lose your display, can you take back its allowance?**

Imagine you give a CrowPanel 1,000 credits to keep a conversation going
on its screen. It spends 300 on replies. Then you leave it on a train.

Under this proposal, you could close its prepaid session from home.
If no purchase is underway, you could collect the **700 unused credits**
in OakGate or put them toward a replacement display.

!!! note "Where things stand"
    Clear402 has demonstrated prepaid sessions with Goose. Today's
    SmartThing firmware keeps credits on the device. This is a proposed
    way to fund a future SmartThing.

## Who holds which key?

| | What the key lets you do |
| --- | --- |
| **The display holds a Session API Key** | Choose a compatible model and buy replies. It cannot withdraw the balance or send it to a wallet. |
| **You keep a Recovery Key** | Stop future purchases, resolve an interrupted payment and collect the unspent balance. This key cannot buy replies. |

Either key can check the balance or start a top-up. You could scan a
payment request on the display with OakGate and add more of the same
credit. Running out pauses purchases. Topping up lets the display use
the same spending key again.

## What happens when you close the session?

Closing permanently disables the spending key. An answer already in
progress may still incur a charge. If that last reply costs 20 credits,
you get **680 credits back** instead of 700.

Clear402 returns the remainder as a **Credit Key**. You can redeem it
in your wallet or use it to fund a new session. Keep the Recovery Key
separate from the display so you can do this even if the device is gone.

## What if someone copies the display’s key?

> **Delegate consumption authority without delegating the ability to recirculate purchasing power.**

With 700 credits left, someone could use the copied key to buy 700 credits’
worth of AI replies. They could even sell access to those replies. But
they couldn’t use that key to put the credits in their own wallet or send
them to another person. After each reply, the change stays in the session.

!!! warning "Close a compromised session before adding more credits"
    A copied key can spend future top-ups too. Keep the Recovery Key off
    the display and use it to close the session promptly. You can reclaim
    only what remains after outstanding purchases settle.

[See how CrowPanel top-ups work today](milestone-005.md) ·
[Read the full 007 proposal](https://github.com/trbouma/smartthing/blob/main/docs/007-ephemeral-api-keys-for-funded-things.md)
