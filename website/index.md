---
title: SmartThing
hide:
  - navigation
  - toc
---

<div class="intro">
<div>
<p class="eyebrow">SmartThing &nbsp; / &nbsp; Mainstay</p>
<h1>Give a thing an allowance.<br>Let it buy intelligence.</h1>
<p><strong>A device can possess purchasing power simply by holding a token.</strong></p>
<p>Give SmartThing a ten-credit token. It spends one credit on a haiku and keeps the other nine in a new token. No wallet app needed on the device.</p>
<a class="md-button md-button--primary" href="milestone-001/">Explore Funded Things</a>
<a class="md-button" href="try/">Try the prototype</a>
</div>
<figure class="demo">
<div class="device">
<div class="display">
<div class="status"><img src="assets/smartthing-logo.svg" alt="">Infinite Haiku</div>
<p>First snow on the path<br>Two foxes cross in silence<br>Before I turn back</p>
<div class="remaining">9 credits left</div>
<div class="key">Next haiku &nbsp; · &nbsp; 1 credit</div>
</div>
</div>
<figcaption>Illustration after one purchase from a ten-credit budget</figcaption>
</figure>
</div>

## How a pocket device pays its way

<div class="steps" markdown>
<div markdown>

### 01 &nbsp; Fund it

Send credits from OakGate over Bluetooth or [scan a CrowPanel QR code](milestone-005.md) to add one credit. Once set up, the device can work without the phone or a computer.

</div>
<div markdown>

### 02 &nbsp; Ask it

SmartThing checks the price over Wi-Fi. When you buy an answer, Clear402 sends the request to an AI model and returns the result and any change.

</div>
<div markdown>

### 03 &nbsp; Top it up

At zero credits, purchases stop. Bring the phone back to add more. You can also add credits before the balance runs out.

</div>
</div>

## Can you take back a device’s allowance?

We’re exploring a way to let a display buy AI replies while you keep
the key that can withdraw its unused credits. Someone who copies the
display’s key could spend the whole allowance on replies, but couldn’t
transfer those credits to a wallet.

[Explore 007 — Ephemeral API Keys for Funded Things](milestone-007.md)

## A pocket-sized point of sale

The Waveshare collected two one-credit payments and kept them through
a restart. We tapped **Sweep Credits** to move both into OakGate over
Bluetooth. The wallet received two credits and the terminal returned to zero.

[Explore 006 — Standalone Bluetooth Point of Sale](milestone-006.md)

## Six apps, one device at a time

**Block Monitor** shows the latest Bitcoin block every ten minutes for free. [See how the apps are built and installed](milestone-002.md), and how to switch between them without flashing again.

**Infinite Why** follows a question from one explanation to the next. Start with “Why is the sky blue?” and see where the next five questions take you.

**Infinite Haiku** carries an image from the last poem into a new one. A snowy path might become a moonlit garden.

**[Chatterbox](try.md#chatterbox)** gives Pip and Kit a topic to discuss on Waveshare or CrowPanel. Each reply costs one credit and stays on screen for ten full minutes before the next request. Pause for more reading time.

**Random Trivia** brings up a new fact on demand. In optional hourly mode the display wakes for a new fact every hour. Asking for a new fact restarts the hour. Waking the screen to read it does not. Leave that mode off for manual spending only.

**[World Brief](daily-brief.md)** brings a compact geopolitical briefing to CrowPanel at 6 AM, noon and 6 PM. Each edition costs one credit.

## A poem, a news brief, then a household tip

Daily Mix changes the screen every ten minutes. Press **Brief Now** to
buy a GDELT headline briefing between turns. The next card still arrives on schedule.

[Explore 004 — Ambient and On-Demand Intelligence](milestone-004.md)

## Pay for the next briefing

We scanned the CrowPanel with OakGate and added one credit. After a restart,
the balance had gone from **62 to 63** and Daily Mix was still running.

[Explore 005 — QR Top-Ups and the Clear402 Funding Gateway](milestone-005.md)

## Could a display give a credit back?

Imagine a library display that buys a new Chatterbox reply and gives one
visitor a credit to ask a question of their own. [003 — The Float](milestone-003.md)
explores how the device could share its allowance within a sponsor’s budget.

<div class="campaign" markdown>
<div markdown>

## What we proved

A working ESP32-S3 prototype bought AI responses with its own prepaid credits and received a local top-up from a phone. The person using it needed no AI provider login, subscription or API key. Wi-Fi is still required for answers.

[Read milestone 001](milestone-001.md) · [Explore the source code](https://github.com/trbouma/smartthing) · [Meet the Mainstay family](https://mainstay.safebox.dev/product-family/#smartthing)

[View the full-page ad](allowance.md)

</div>
<a href="allowance/" aria-label="View the SmartThing allowance ad">
  <img src="assets/smartthing-allowance.png" width="1086" height="1448" loading="lazy" alt="SmartThing with one credit left beside a penny">
</a>
</div>
