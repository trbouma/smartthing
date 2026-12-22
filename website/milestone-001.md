---
description: Follow ten credits through a working prototype that buys AI answers over Wi-Fi, keeps the change and accepts local top-ups.
---

# 001 — Funded Things

**22 December 2026 · Working prototype**

Imagine handing a child a pocket-sized question box before a museum visit.
It has ten credits. They can spend all ten exploring why a dinosaur had
feathers, or save some for the trip home. They never have to sign in to
an AI service. When the box runs out, you decide whether to add more.

That museum visit is an example. The device behind it is real.

## What happened on the device?

We used a Waveshare ESP32-S3 touchscreen to buy answers from a language
model over Wi-Fi. The device kept the change for its next request. We also
topped it up from a nearby Android phone using Bluetooth.

The phone can leave after the transfer. The device still needs Wi-Fi to
reach the AI service, and the model runs remotely.

## Follow ten credits

Here is an example at the pilot price of one Inference Credit per answer.

| Action | Cost | Left on the device |
| --- | ---: | ---: |
| Load ten credits | — | 10 |
| Check the offer | Free | 10 |
| Ask the first question | 1 | 9 |
| Read the next page of the answer | Free | 9 |
| Press **Why?** for a follow-up | 1 | 8 |
| Add five credits from a phone | — | 13 |

Think of handing over a ten-unit note for a one-unit purchase. The device
gets a new nine-unit note back. It can use that change again. If you add
more while it still has credits, it can hold the extra tokens in reserve.

## Who does what?

- [Clear](https://trbouma.github.io/clear/) issues the credits under the treasury's authority and checks whether they have already been spent.
- [OakGate](https://trbouma.github.io/oakgate/) lets the person funding the device send credits from a wallet.
- **SmartThing** holds the budget, checks the price and requests an answer.
- [Clear402](https://trbouma.github.io/clear402/) accepts the payment, arranges the AI request and returns any change. In this pilot it reaches Mistral Small through OpenRouter.

The service operator manages the provider account. The device owner can
choose a small budget without handing over an API key or opening a recurring subscription.

## What else could this make possible?

A classroom could share a question box with a weekly allowance. A field
sensor could spend a credit to ask for help interpreting an unusual reading.
Both are ideas to test. The next question is whether people can tell when
they are spending, see what remains and confidently add more.

[Try SmartThing](try.md){ .md-button .md-button--primary }
[Read the technical milestone](https://github.com/trbouma/smartthing/blob/main/docs/001-funded-things.md){ .md-button }
