---
title: Standalone Bluetooth Point of Sale
description: Follow two one-credit sales from a pocket-sized Waveshare terminal into an OakGate wallet in one Bluetooth sweep.
---

# 006 — Standalone Bluetooth Point of Sale

**Two sales. Two credits on the terminal. One transfer to the wallet.**

Imagine running a small stall. Customers pay one credit at a time. You
want to put the proceeds in your wallet when you close up, without
keeping your phone at the counter all day. That’s what we tested with
a pocket-sized Waveshare terminal and OakGate.

The first hurdle was the screen. At 1.8 inches, the QR code was hard
for the phone’s camera to read. Bluetooth let the customer pick up the
same request without using the camera.

## One credit at the counter

<div class="steps" markdown>
<div markdown>

### 1 · Ask for payment

Tap **Request 1 credit** on the terminal. It shows a QR code, an
eight-character code and a countdown. The request lasts five minutes.

</div>
<div markdown>

### 2 · Check and approve

In OakGate, choose **Scan → Scan via Bluetooth**. Compare the codes on
both screens. If they match, tap **Codes match · Review**. Check for
**1 Inference Credit from Clear Brazil** and approve once.

</div>
<div markdown>

### 3 · Wait for the receipt

The terminal checks with Clear Brazil over Wi-Fi. It displays
**Payment received** after it saves the credit and reads it back.
The credit stays on the terminal.

</div>
</div>

If the codes differ, cancel. If Bluetooth is unavailable, scan the same
QR code with the camera. Once you’ve approved a payment, let the terminal
finish checking it. **Don’t pay a second time if the connection drops.**

## At closing time, sweep the credits

A **sweep** moves all the credits saved on the terminal into your wallet
in one go. This time you’re receiving credits, so start on OakGate’s
**Receive** page.

1. Tap **Sweep Credits** on the Waveshare. In OakGate Wallet 0.11, choose
   **Receive → Receive via Bluetooth → Connect to SmartThing**.
2. Check the total and compare the **16 characters** on both screens.
   If they match, tap **Codes match - Send all** on the terminal and
   **Codes match · Receive** on the phone.
3. Return to OakGate and check the deposit. The terminal checks with
   Clear Brazil over Wi-Fi before clearing the original credits.

## What happened in the live test?

On 26 December 2026, we watched the first payment take the terminal from
zero to one credit. By the time we installed the sweep update, it held
two. Both survived the update and restart.

| Where we checked | What we found after the sweep |
| --- | --- |
| OakGate wallet | **2 Inference Credits received** in one collection |
| Clear Brazil | Two one-credit tokens exchanged for one two-credit token, with **no fee** |
| Waveshare terminal | **0 credits left** and no payment pending |

Bluetooth did two different jobs. At checkout it carried a public payment
request. At closing time it carried the encrypted credits themselves.
The terminal talks directly to Clear Brazil over Wi-Fi. It can operate
without a wallet app or a computer beside it.

!!! note "Keep the terminal with you"
    Anyone holding the terminal can start a sweep. It stores up to 32
    one-credit payments. If a transfer is interrupted, use the same wallet
    to finish it. Check OakGate for the deposit before starting another sale.

[Set up a Waveshare POS](https://github.com/trbouma/smartthing#waveshare-pos) ·
[Compare a CrowPanel top-up](milestone-005.md) ·
[Read the full milestone and test evidence](https://github.com/trbouma/smartthing/blob/main/docs/006-standalone-bluetooth-point-of-sale.md)
