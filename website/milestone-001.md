---
description: Follow ten credits through a working prototype that buys AI answers over Wi-Fi, keeps the change and accepts local top-ups.
---

# 001 — Funded Things

**22 December 2026 · Working prototype**

**A device can possess purchasing power simply by holding a token.**

Imagine sending a ten-credit token from your phone to a pocket-sized
question box before handing it to a child at a museum. You can put your
phone away. The box has its own allowance.

The child can spend all ten credits exploring why a dinosaur had feathers,
or save some for the trip home. The box pays for each answer with the
token and keeps the change for the next question. It needs no wallet app,
and the child never has to sign in to an AI service.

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

## What if the question box gets lost?

Imagine the child leaves the box on a bench just before the five-credit
top-up. Whoever finds it could spend the eight credits still on the box.
Could they take another ten from your phone?

**No.** You gave the box credits to spend. You kept control of your
wallet. That’s **funded spending**. You can stop adding credits, though
you generally can’t take back the ones you already sent.

With **delegated spending**, you would give the box permission to charge
your account under rules you set. You could limit it to ten credits and
revoke that permission if the box went missing. Both approaches can set
the same budget. The difference is what the box carries away with it.

[See how the same choice works for AI assistants in Clear402 004](https://trbouma.github.io/clear402/milestone-004/).

## Who does what?

- [Clear](https://trbouma.github.io/clear/) issues the credits under the treasury's authority and checks whether they have already been spent.
- [OakGate](https://trbouma.github.io/oakgate/) lets the person funding the device send credits from a wallet.
- **SmartThing** holds the budget, checks the price and requests an answer.
- [Clear402](https://trbouma.github.io/clear402/) accepts the payment, arranges the AI request and returns any change. In this pilot it reaches Mistral Small through OpenRouter.

The service operator manages the provider account. The device owner can
choose a small budget without handing over an API key or opening a recurring subscription.

## Prepaid Intelligence

What if the question box came with **100 credits included**? You could
give it as a birthday present. The family connects it to Wi-Fi, and the
first question is ready to ask. At one credit an answer, that gift could
pay for a hundred small discoveries.

When the credits run out, the family decides whether to add more. Someone
could even send another ten credits from a nearby phone as a gift. There’s
no monthly bill to cancel.

That’s the idea behind **Prepaid Intelligence**. SmartThing already buys
answers, keeps change and accepts Bluetooth top-ups. Selling it with the
first allowance included is a product idea to test.

## What else could this make possible?

A classroom could share a question box with a weekly allowance. A field
sensor could spend a credit to ask for help interpreting an unusual reading.
Both are ideas to test. The next question is whether people can tell when
they are spending, see what remains and confidently add more.

[Try SmartThing](try.md){ .md-button .md-button--primary }
[Read the technical milestone](https://github.com/trbouma/smartthing/blob/main/docs/001-funded-things.md){ .md-button }
