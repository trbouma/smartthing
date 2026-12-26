---
title: Standalone Bluetooth Point of Sale
description: See how a pocket-sized Waveshare terminal collected one Inference Credit from OakGate and saved it on the device.
---

# 006 — Standalone Bluetooth Point of Sale

**The camera struggled to read the tiny screen. The phone could still ask
the terminal what to pay.**

Our first attempt used a QR code on a 1.8-inch display. Even when the code
filled the screen, the camera had trouble picking out the fine detail.
So we gave the phone a second way to read the same request. We tried it
with a Waveshare terminal and an Android phone running OakGate Wallet 0.10.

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

## Where did the credit go?

On 26 December 2026, the terminal went from **zero stored credits to one**.
It had no payment left to collect. Clear Brazil also showed a one-credit
request marked **claimed**. We checked the terminal’s count without
copying the credit off the device.

Bluetooth carries the request. The payer authorizes the transfer in
OakGate. The terminal uses Wi-Fi to collect a digital token directly from
Clear Brazil, the service that issues the credits. No computer has to stay
connected, and the terminal needs no wallet app of its own.

!!! note "Before trying the pilot"
    The original pilot collected up to 32 one-credit payments. The newer
    [Sweep Credits build](https://github.com/trbouma/smartthing#sweep-credits-to-oakgate)
    adds a way to move them together to OakGate Wallet 0.11. The live test
    above covered collection only. Keep the terminal in your possession.
    Anyone holding it can start a sweep.

[Set up a Waveshare POS](https://github.com/trbouma/smartthing#waveshare-pos) ·
[Compare a CrowPanel top-up](milestone-005.md) ·
[Read the full milestone and test evidence](https://github.com/trbouma/smartthing/blob/main/docs/006-standalone-bluetooth-point-of-sale.md)
