---
description: A display could buy its own AI replies and give a nearby visitor one credit to try the service.
---

# 003 — The Float: Autonomous Value Distribution by Funded Things

**23 December 2026 · Proposed experiment**

Imagine a little e-paper display in a library. Two characters, Pip and
Kit, are debating whether to answer a ringing telephone on the Moon.
Every ten minutes or so, one of them has something new to say.

Below the conversation is an invitation. **Take one credit. Ask your own question.**

You open OakGate, compare the code on your phone with the one on the
display and accept the credit over Bluetooth. Once your wallet confirms
it, you can spend it on a service that accepts that credit. You could
even ask who was calling.

## Why a float?

A cashier keeps small change in the till. A display could do the same
with digital credits. It keeps a little of its allowance ready to give
away, separate from the money it uses to keep the conversation going.

<div class="steps" markdown>
<div markdown>

### 01 &nbsp; Make change

The display starts with **123 credits**. It asks the mint for one credit
to hand out and keeps 122 for itself. It still holds all 123.

</div>
<div markdown>

### 02 &nbsp; Buy a reply

Chatterbox spends one operating credit on a new reply. The display now
holds **121 operating credits** and **one giveaway credit**.

</div>
<div markdown>

### 03 &nbsp; Share a credit

A visitor collects the credit. The display has **121 left**. If nobody
collects it, the display keeps **122** and can offer that credit again.

</div>
</div>

## What stops the display from giving everything away?

The sponsor chooses whether to offer credits and how much to set aside.
Only one visitor can collect per new reply. Turning the wheel to read
another page or waking the screen never unlocks a second credit. Someone
could return for another turn. The display does not need to identify
each visitor to enforce its budget.

A prepared credit can travel over Bluetooth even if the display loses
Wi-Fi. The phone still needs a connection to confirm the credit with
the mint. If confirmation is interrupted, the display sets that credit
aside until it knows what happened.

!!! note "What works today"
    A phone can already top up a SmartThing over Bluetooth, and the
    device can buy answers over Wi-Fi. Giving a credit back to a phone
    is proposed. CrowPanel hardware tests are still ahead.

[How Clear could make change](https://trbouma.github.io/clear/token-splitting/) ·
[Read the design for 003](https://github.com/trbouma/smartthing/blob/main/docs/003-the-float.md) ·
[Explore Funded Things](milestone-001.md)
