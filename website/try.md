---
description: Check the offer for free, add Inference Credits over Bluetooth and buy your first answer on SmartThing.
---

# Try SmartThing

Start with a Wi-Fi connection and an **empty** Waveshare device running
SmartThing. The CrowPanel E-Paper build still needs physical verification.
If you are starting with factory firmware, follow the
[board selection and backup instructions](https://github.com/trbouma/smartthing#build-and-install)
before uploading anything.

## Check the price for free

From the repository on a trusted Mac with Python 3.12 and Poetry installed,
connect the board by USB and run the following commands.

```sh
poetry install
poetry run python tools/load.py --target waveshare --standalone
```

Enter the Wi-Fi details and a question at the prompts. On the board choose
**Check offer**. Look for **Offer verified**. Checking the offer costs
nothing. The standalone device can now run from its own power source.

## Add a small budget

Use the OakGate Android wallet with Bluetooth support and **Inference
Credits from Clear Brazil**. Two credits are enough for a first question
and a follow-up.

1. In OakGate choose **Send payment → Issue token**. Keep the issued token page open.
2. On SmartThing choose **Top up → Receive via Bluetooth**.
3. On the phone choose **Send via Bluetooth**. Compare all 16 characters on the screens before sending.
4. Verify the amount and eight-character receipt on both devices. If they match, choose **Accept credits** on SmartThing.
5. Wait for **Credits saved** and the restart. Check the balance before removing the saved copy from OakGate.

!!! warning "Treat the token like cash"
    Issuing a token withdraws the credits even if you cancel the transfer.
    If the connection drops, check the board before trying again. Never spend
    a second copy. Anyone with access to the board's flash may be able to
    recover its credits and Wi-Fi password.

## Buy an answer

Choose **Check offer**, then **Answer**. The first answer costs one credit.
**Next page** is free. **Why?** buys another answer. If a payment is
pending, use **Check receipt** and follow the
[recovery guide](https://github.com/trbouma/smartthing#battery-mode)
before trying another purchase.

Leave automatic Trivia off until you want the device to spend on its own.
Hourly mode spends one credit per automatic fact. Only requesting a new fact restarts the hour during a session. Keep personal
details out of prompts and verify important answers independently.

## Chatterbox

Give two friends a conversation starter. What would Pip and Kit say if
they found a working telephone on the Moon? Each reply draws on your topic
and the last thing the other speaker said.

On a Waveshare with current firmware and a standalone session, run

```sh
poetry run python tools/load.py --target waveshare --switch --mode chatterbox
```

**This authorizes one credit per turn, up to the full balance.** Confirm
the device and enter your topic. After ten minutes, Pip opens the conversation.
You can unplug USB if the device has battery power and Wi-Fi.

The countdown starts when the reply appears. You get ten full minutes before
the next request. For longer replies, tap **Prev** or **Next** beside the
page count. Paging costs nothing and leaves the countdown running.
Tap **Pause** for more time and **Resume** to start a fresh ten-minute countdown.
At zero, you can still page through the final reply.
A Bluetooth refill starts a new ten-minute countdown after restart unless paused.
If a payment needs review, resolve it before continuing.

[Build instructions, modes and troubleshooting](https://github.com/trbouma/smartthing#smartthing)
