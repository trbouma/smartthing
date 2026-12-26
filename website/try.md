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

![Kit replying on CrowPanel with a wheel prompt for page two](assets/chatterbox-crowpanel.png)

*CrowPanel software preview. Physical testing is pending.*

On a board with current firmware and a standalone session, choose the command for your display.

```sh
poetry run python tools/load.py --target waveshare --switch --mode chatterbox
poetry run python tools/load.py --target crowpanel --switch --mode chatterbox
```

**This authorizes one credit per turn, up to the full balance.** Confirm
the device and enter your topic. After ten minutes, Pip opens the conversation.
You can unplug USB if the device has battery power and Wi-Fi.

The countdown starts when the reply appears. You get ten full minutes before
the next request. Paging costs nothing and leaves the countdown running.

- **Waveshare** — Tap **Prev** or **Next** to change pages. Tap **Pause** or **Resume** to control the conversation.
- **CrowPanel** — Turn the wheel to change pages. Press **OK** to pause or resume. Press **MENU** to see your balance, then **OK** to receive credits over Bluetooth.

For a [one-credit CrowPanel QR top-up](milestone-005.md), press **MENU**
and move the wheel toward **NEXT**. Open **Scan** in OakGate and approve
the request once.

For Bluetooth, issue 1–100 Clear Brazil Inference Credits in OakGate and choose **Send via Bluetooth**.
Compare the pairing code, then check the amount and receipt on both devices
before accepting on the board. Chatterbox uses Wi-Fi to pay Clear402 from the saved balance.

Resuming starts a fresh ten-minute countdown.
At zero, you can still page through the final reply.
A Bluetooth refill starts a new ten-minute countdown after restart unless paused.
If a payment needs review, resolve it before continuing.

[Build instructions, modes and troubleshooting](https://github.com/trbouma/smartthing#smartthing)
