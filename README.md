<p align="center">
  <img src="assets/smartthing-logo.svg" width="144" alt="SmartThing">
</p>

# SmartThing

**Give a thing an allowance.**<br>
**Let it buy intelligence.**

SmartThing is part of the [Mainstay family](https://mainstay.safebox.dev/product-family/).
You can top it up from OakGate over Bluetooth or scan a one-credit QR code on CrowPanel. It pays [Clear402](https://trbouma.github.io/clear402/)
for each answer over Wi-Fi and keeps the change for the next request.

[Visit the SmartThing site](https://smartthing.safebox.dev/) · [001 — Funded Things](docs/001-funded-things.md) · [002 — SmartThing Application Architecture](docs/002-smartthing-application-architecture.md)

[003 — The Float: Autonomous Value Distribution by Funded Things](docs/003-the-float.md)
proposes letting a display set aside part of its allowance for nearby visitors.
[Read the overview](website/milestone-003.md).

[004 — Ambient and On-Demand Intelligence](docs/004-ambient-and-on-demand-intelligence.md)
shows how a CrowPanel buys a World Brief on request and resumes its regular rotation.
[Read the overview](website/milestone-004.md).

[005 — QR Top-Ups and the Clear402 Funding Gateway](docs/005-qr-top-ups-and-the-clear402-funding-gateway.md)
records a live OakGate top-up that took a CrowPanel from 62 to 63 credits.
[Read the overview](website/milestone-005.md).

[006 — Standalone Bluetooth Point of Sale](docs/006-standalone-bluetooth-point-of-sale.md)
follows two one-credit payments through local storage on a Waveshare
ESP32-S3 and one Bluetooth sweep into OakGate Wallet 0.11.
[Read the overview](website/milestone-006.md).

[007 — Ephemeral API Keys for Funded Things](docs/007-ephemeral-api-keys-for-funded-things.md)
proposes giving the device a spending key while the owner keeps a separate
Recovery Key to reclaim unused credits.
[Read the overview](website/milestone-007.md).

## SmartThing app library

The [Waveshare POS](#waveshare-pos) is a separate build that collects and sweeps credits.
The standard firmware includes the following apps for each board. Once you’ve [installed current firmware](#build-and-install), you
can [switch apps over USB](#choose-a-mode) without reflashing. The loader
calls each app a **mode**.

| App | What you get | Waveshare | CrowPanel | Cost |
| --- | --- | :---: | :---: | --- |
| [Block Monitor](#block-monitor) `blockmonitor` | Latest Bitcoin block and statistics every 10 minutes | Yes | Yes | Free |
| [Infinite Why](#choose-a-mode) `why` | Follow each answer with another “Why?” | Yes | Yes | 1 credit per answer |
| [Infinite Haiku](#choose-a-mode) `haiku` | A new poem inspired by the previous one | Yes | Yes | 1 credit per poem |
| [Chatterbox](#chatterbox) `chatterbox` | Two voices take turns with ten minutes to read each reply | Yes | Yes | 1 credit per turn |
| [Random Trivia](#random-trivia) `trivia` | A new fact on demand or hourly | Yes | Yes | 1 credit per fact |
| [World Brief](#world-brief-on-crowpanel) `brief` | A compact geopolitical briefing on schedule or on demand | No | Yes | 1 credit per briefing |

**Try it for free.** Block Monitor needs only Wi-Fi after setup. Paid apps
share the device’s balance of Clear Brazil Inference Credits. You can
[top up from OakGate](#top-up-from-oakgate-over-bluetooth) and use the
remaining credits across apps.

**Automatic spending** starts when you select Chatterbox (one credit per turn), select World Brief or enable
`--hourly` for standalone Trivia on a funded device. World Brief buys at
06:00, noon and 18:00 Toronto time by default. [Daily Mix](#world-brief-on-crowpanel) buys news every hour and can buy a morning collection. Switch to Block Monitor to
stop scheduled purchases and keep your balance.

CrowPanel support is experimental. The funded pilot has displayed a World Brief after payment recovery.
See the [World Brief guide](website/daily-brief.md) and
[Clear402 milestone 012](https://github.com/trbouma/clear402/blob/main/docs/012-pay-per-briefing-intelligence-services.md)
for the briefing service.

## Infinite Why, Infinite Haiku and Random Trivia

Ask a question, then select **Why?**
to explore the cause behind each answer. Or give **Infinite Haiku** an opening
image and select **Next haiku** to carry one image from the previous poem into
a new scene. Each result shows the remaining credits, including zero.

Each purchase buys one Clear402
chat completion with one Clear Brazil Inference Credit. A 100-credit token
can fund up to 100 settled answers at this price. Chatterbox and standalone Trivia with `--hourly` spend automatically. World Brief uses its own schedule.

The ESP32 connects directly to Clear402 over Wi-Fi. After a one-time USB
setup, standalone mode keeps the latest Cashu token and conversation state
on the board. The original USB mode keeps an encrypted journal on the Mac.
Neither mode needs a provider API key on the board.

## Choose a display

| Device | PlatformIO target | Controls | Status |
| --- | --- | --- | --- |
| Waveshare ESP32-S3-Touch-AMOLED-1.8 V1 or V2 | `smartthing` (default) | 368 × 448 touchscreen | Existing target |
| Elecrow CrowPanel ESP32-S3 E-Paper 5.79″ N8R8 | `crowpanel` | 792 × 272 landscape, keys and wheel | Experimental, funded pilot |
| Same CrowPanel, hardware check only | `crowpanel-check` | Sample poem and key names | No Wi-Fi, Bluetooth, journal or payments |

Both application targets share Why, Haiku, Trivia, the loader, Clear402 client, token
consolidation and recovery logic. Choose the board at build time. The loader
recognizes the running application over USB. It cannot select firmware for you.
See [Build and install](#build-and-install) before connecting a new board.

On CrowPanel, press **OK** (wheel click) for the action shown at bottom right.
Where the instructions say to tap **Top up**, press **MENU**. **EXIT** returns
from the guide, credit summary or offer review and cancels a pending Bluetooth
transfer. Turn the wheel to page through a long answer. Turning past the last
page never buys an answer. Release the controls after each refresh before
pressing again. The hourly Trivia option still spends automatically when enabled.

E-paper can retain the last visible page without power. Treat on-screen balances
and pairing codes as stale after shutdown. Restart before interacting. Display
power-off between updates does not put the ESP32 into deep sleep.

## Set up Poetry

Use Python 3.12 and Poetry 1.8 or newer. From the repository root, run

```sh
poetry env use python3.12
poetry install
```

Poetry creates the project environment in `.venv` and installs the USB
loader dependencies and PlatformIO CLI from `poetry.lock`. Use
`poetry install` after pulling changes and `poetry update` when you want
to refresh the Python dependencies. Commit the resulting lockfile.
PlatformIO manages the ESP32 toolchain and C++ libraries pinned in
`platformio.ini`.

## Confirm the USB target

Every `tools/load.py` run shows the detected display, serial port, protocol,
balance when available and intended action. Check these details even when
using `--port`. Type `y` or `yes` to proceed. Enter or any other response
cancels before the loader asks for secrets, opens a journal or changes the
device. Only read-only USB queries run before confirmation.

For recovery, the mode comes from the encrypted journal after confirmation.
Moving a Mac journal to the board still requires the separate `MOVE` prompt.
Add `--target waveshare` (V1 or V2) or `--target crowpanel` to require a
matching display report before any session access. Without it, the existing
automatic identification and confirmation still apply. Use `--port` to
choose the physical device when more than one is attached.

## Choose a mode

Connect an idle standalone board by USB and run **one** command from the
repository root. Match `--target` to your board and use the mode name from
the [app library](#smartthing-app-library). Switching replaces the last
response and keeps Wi-Fi, active credits and reserves. Finish any pending
payment first.

```sh
poetry run python tools/load.py --target waveshare --switch --mode blockmonitor
poetry run python tools/load.py --target waveshare --switch --mode why
poetry run python tools/load.py --target waveshare --switch --mode haiku
poetry run python tools/load.py --target crowpanel --switch --mode trivia
poetry run python tools/load.py --target crowpanel --switch --mode brief
```

For Why or Haiku, enter a question or opening image. Return chooses the default, “The first
snow of winter” for Haiku. Tap **Check offer**, then **Write haiku** or
**Answer** to buy the first response. Each subsequent paid tap costs one
credit. Haiku requests three lines in a 5–7–5 pattern. The model may vary
the form. Longer responses can be paged through at no extra charge.

For a new budget, add `--mode haiku` or `--mode why` to `--fund` with or
without `--standalone`. New sessions default to Why. Use `--resume` without
a mode for a Mac journal. The board and journal remember the mode, and older
sessions resume in Why. Switching itself is free. The selected app’s spending schedule takes effect immediately.

## Block Monitor

Both boards can show the latest Bitcoin block for free. The device fetches
[recent blocks from mempool.space](https://mempool.space/api/blocks) over
HTTPS at startup and every ten minutes. Each snapshot shows block height,
block time in UTC, transaction count, size in bytes, weight in weight units
and the last twelve characters of the block hash. **Checked** is the time
of the last successful refresh. Multiple blocks may arrive between checks,
or the same block may still be the latest.

On CrowPanel, standalone Block Monitor uses the same seven windows as Daily
Mix and refreshes the [BTC/USD price](https://mempool.space/api/v1/prices)
on each ten-minute check. If the quote fails, the header shows **USD unavailable**.
The footer retains the hash suffix, exact byte count and weight.

[Update the firmware](#build-and-install) once. To switch an idle standalone
device using its saved Wi-Fi, choose the matching target.

```sh
poetry run python tools/load.py --target waveshare --switch --mode blockmonitor
poetry run python tools/load.py --target crowpanel --switch --mode blockmonitor
```

For an empty device, replace `--switch` with `--standalone` and enter Wi-Fi
details. No token or API key is needed. A switch replaces the previous answer
and stops scheduled purchases. Active and reserve credits remain available.
Finish any pending payment first. Block Monitor sends no payment information
and the public service can see the device's outgoing IP address.

If a refresh fails, the last snapshot stays on screen marked **Stale**.
The device retries on its next ten-minute check. Block data lives in RAM,
so a restart needs Wi-Fi and network time for the first snapshot. Block
Monitor uses the Sectigo R46 root separately from the Clear402 trust anchor.

## World Brief on CrowPanel

Start with the [CrowPanel hardware checks](#crowpanel-first-boot). On an empty
board running the CrowPanel application, provision Wi-Fi without funds.

```sh
poetry run python tools/load.py --standalone --mode brief
```

Wait for network time, then press **OK** to check the live offer for free.
Use **MENU** for a Bluetooth top-up. To load a token during setup, add
`--fund` to the command above. For an already provisioned CrowPanel, use
the following command to retain Wi-Fi, active credits and reserves.

```sh
poetry run python tools/load.py --switch --mode brief
```

**Selecting this mode authorizes automatic purchases.** For a ten-minute
schedule on a provisioned CrowPanel, use the actual USB serial port.

```sh
poetry run python tools/load.py --port /dev/cu.usbserial-10 --target crowpanel --switch --mode brief --brief-10m
```

**Daily Mix** advances at each ten-minute clock boundary. It opens with history,
then cycles through live World Brief, motivation, poetry, household tips and
Block Monitor. The block page fetches the latest Bitcoin height, mining time,
hash suffix, transaction count, size and weight from mempool.space for free.
The header shows BTC/USD from mempool.space/api/v1/prices in whole dollars, refreshed
on each block turn or USB `mix_block` preview. No credits are used.
If the price lookup fails, it shows USD unavailable. A failed block fetch marks
any previous block reading stale.
Each local category has 16 cards in a device-randomized order.
Only news costs a credit, every sixth turn (up to 24 credits per day).
Brief Now buys a separate edition without moving the rotation. The device
saves its position before each update, skips missed slots and continues
local cards with a synchronized clock when credits run out.
Switch to brief without `--brief-10m` to return to the daily schedule.
Leaving Chatterbox ends the giveaway budget and returns any unclaimed Float
credit to operating funds. Complete pending payments or deliveries first.

### Optional morning collection

With Clear402's Daily Mix route enabled and the updated firmware installed,
opt into one **additional** Inference Credit per morning.

```sh
poetry run python tools/load.py --target crowpanel --port /dev/cu.usbserial-10 --switch --mode brief --brief-10m --daily-collection
```

The device checks at **06:05 Toronto time** (or 06:05 UTC with `--timezone UTC`).
A synchronized, funded, idle board on Wi-Fi reserves the date before checking
the offer. Missed mornings and unavailable offers are skipped. A restart
cannot trigger a second attempt for the same date. No automatic catch-up.
Omit `--daily-collection` when switching to stop collection purchases.

Each purchase adds 16 cards per local category. The CrowPanel alternates
those cards with its built-in deck and keeps the last collection between
restarts. Budget up to **25 credits
per 24 hours** including news, plus manual requests. The cache stores only
public text in two slots. The encrypted journal selects the verified slot
and saves the replacement token together. Pending collection purchases
require compatible firmware. Use **Resume purchase** to recover the same
edition before switching modes or updating the device.

**Default schedule.** At 06:00, 12:00
and 18:00 Toronto time the board buys a new edition for one Clear Brazil
Inference Credit, up to three scheduled credits per local day. Add
`--timezone UTC` to either command for UTC. Toronto follows daylight saving.
The network clock must synchronize after boot and at least once per day.
Keep the board powered and connected. The board checks the scheduled
minute while awake. It does not wake from power-off or buy missed slots.

**Scheduled news** uses standard World Brief (Mistral Small, 24 hours)
on both the three-edition schedule and the ten-minute Daily Mix rotation.
**Brief Now** uses [The GDELT Project](https://www.gdeltproject.org/)
headlines observed in the last 30 minutes, summarized by Nemotron. The
time identifies the snapshot. An event itself may be older. The GDELT
edition is labelled beside its UTC cutoff. No loader change is needed.

**OK** opens **Brief Now** when funded. Check the price and next slot,
then press **OK** again to buy or **EXIT** to cancel. Manual requests cost
one additional credit and never reset the schedule. Switch to manual
Trivia with `poetry run python tools/load.py --switch --mode trivia` to stop.
A switch replaces the displayed answer and is blocked during recovery.

The device requests an unpaid edition from `/v1/briefings?route=world-brief`
for scheduled news or `/v1/briefings?route=world-brief-gdelt` for Brief Now.
If GDELT is unavailable, the board does not buy a substitute.
A pending GDELT purchase uses journal envelope version 6 so older firmware
cannot retry it against the standard route. Unmarked pending news payments
still use the original route, including manual purchases from older builds.
It verifies the one-credit price, asset, model, challenge, time window and
display limits. It records the scheduled slot before network work. The
encrypted payment checkpoint binds the edition, cutoff, request body,
token selection, quote and retry key before submission. If interrupted,
**Resume purchase** uses that exact edition even after the offer expires.
An uncertain purchase blocks new spending. Do not erase a pending session.
The Mac journal stays on the existing chat protocol. Finish recovery in
its saved mode before switching. No partition changes are required.

## Chatterbox

### Optional Float on CrowPanel

The Float lets one visitor collect one Clear Brazil Inference Credit for
each new paid reply. It is off by default. With the matching firmware and
OakGate Wallet 0.9 service and Android app, try a budget of one giveaway
on a standalone CrowPanel with at least three disposable credits.

```sh
poetry run python tools/load.py --target crowpanel --switch --mode chatterbox --float-budget 1 --float-floor 1
```

Use `--standalone` in place of `--switch` on an empty board, then top up.
Each configuration sets a **new** allowance of 1–1,000 giveaways. The
floor defaults to one active credit and limits giveaways only. Ordinary
inference can still run the operating balance down to zero. Top-ups never
raise the allowance. **MENU** shows the operating funds, separate float or
held credit, and remaining giveaway budget.

1. Wait for a paid response and **EXIT Collect 1**. With three starting
   credits, one buys the reply, one stays active and one is set aside.
2. On the phone choose **Receive → Receive via Bluetooth**. Press **EXIT**
   on the panel, then **Connect to SmartThing** on the phone.
3. Compare all 16 characters, tap **Codes match · Receive** and press
   **OK** on the panel. Press **EXIT** before approval to cancel.
4. Close the phone sheet and wait for the wallet to confirm one credit.
   The panel restarts after Bluetooth. **EXIT** checks delivery or resumes
   with the original wallet. It also checks before its next scheduled turn.

**Split pending** locks purchases and top-ups. Restore Wi-Fi and press
**OK** to retry the identical split within Clear’s 24-hour recovery window.
Keep the saved state if unresolved. Never erase or reload it. **Held** means
the note may already have left the device. Retry collection in the same
wallet. The panel cannot give that note to someone else.

Switching without a budget disables the Float and puts an unclaimed note
back into operating funds if there is room. Finish unresolved deliveries or
splits first. Older firmware cannot open a Float session. Switch out of it
before downgrading. The physical Bluetooth handoff still needs testing.

### Running the conversation

Give Pip and Kit a topic. Pip opens with a question and Kit replies.
The two take turns, using the original prompt and the most recent reply.
The screen shows the speaker, the countdown and the remaining credits.

**Selecting Chatterbox authorizes one Inference Credit per turn.**
The app can spend the entire active and reserve balance, including later
top-ups. Start with a few credits. The first request starts after ten minutes.
Each new reply gets ten full minutes on screen before the next request.
Network and payment processing time are additional. The display needs Wi-Fi and power.

On a board already set up for standalone use, install the current
firmware if needed and switch without replacing the saved Wi-Fi or funds.

```sh
poetry run python tools/load.py --target waveshare --switch --mode chatterbox
```

For an empty board, use the following command and top up from OakGate
over Bluetooth. Add `--fund` to load an initial token over USB instead.

```sh
poetry run python tools/load.py --target waveshare --standalone --mode chatterbox
```

For CrowPanel, use `--target crowpanel` instead of `--target waveshare` in either command.
Complete the [first boot checks](#crowpanel-first-boot) before loading any credits.

![CrowPanel Chatterbox preview with Kit and the first of two pages](website/assets/chatterbox-crowpanel.png)

On CrowPanel, turn the wheel to page, click **OK** to pause or resume,
and press **MENU** to inspect your balance. Choose **OK** to receive a
[Bluetooth top-up](#top-up-from-oakgate-over-bluetooth). At zero, **OK**
also opens the balance screen. The countdown updates in whole minutes.
The image is a software preview. Physical testing is pending.

Enter a short public topic such as “A lighthouse keeper hears a knock from
inside the lighthouse lens. Who is there?” or press Return for the default.
The prompt goes to the AI service. Use up to 160 printable ASCII characters.

- On Waveshare, tap **Pause** to stop automatic purchases. If dimmed, wake the display
  first. Tap **Resume** for a fresh ten-minute countdown.
- Long replies on Waveshare show **Prev**, **Next** and a page count. You can page in
  either direction while running, paused or out of credits. Turning a page
  costs nothing and leaves the countdown unchanged.
- Restarting retains the prompt, speaker, latest reply, pause setting and
  credits. An active session starts a new ten-minute countdown. Missed turns never queue.
- At zero, the last reply stays visible. **Top up** continues the conversation
  after the refill and restart, unless you paused it.
- A failed offer check sends no payment and tries again in ten minutes. If a
  payment is uncertain, resolve the same request or receipt on the device
  before automatic turns continue. Never reload the original token.

Chatterbox uses standalone storage. Finish any Mac journal recovery in its
original mode first. Switch to a manual app to stop scheduled purchases.

## Random Trivia

SmartThing picks a random topic and asks for a short, surprising fact.
AI-generated facts can be inaccurate. On an idle, funded standalone device,
enable automatic refresh over USB with

```sh
poetry run python tools/load.py --switch --mode trivia --hourly
```

**Each automatic fact costs one Inference Credit, up to 24 automatic purchases
per day, until the loaded balance runs out.** Manual purchases cost one
additional credit each. Tap **Check offer**, then **Get fact** for the first
fact now, or wait an hour. Tap **Next fact** to request another one.

A new **Get fact** or **Next fact** request starts a fresh hour. Waking the
display, reading pages, checking the offer or viewing balances leaves the
deadline unchanged. If you request a fact at 2:00 and wake the screen at
2:55, the display wakes for the next automatic fact at 3:00. Request a
new fact at 2:55 instead and the next one is due at 3:55.

On the funded Trivia screen, **Next 42:15** means the next automatic
request is due in 42 minutes and 15 seconds. Waveshare updates each
second without waking the dimmed screen. CrowPanel rounds up to whole
minutes. The countdown hides during review, top-up and payment recovery,
and when there are no active credits.

The hourly setting survives power loss. Starting a session or restarting
the board (including after Bluetooth top-up) starts a new hour. Missed
hours never accumulate.
The device checks the one-credit price and change terms before each purchase.
A failed offer check waits another hour. An unresolved payment pauses automatic
purchases until you recover it manually.

To turn automatic spending off, start a new manual session with

```sh
poetry run python tools/load.py --switch --mode trivia
```

Switching replaces the displayed fact and retains the budget. Why, Haiku and
tethered USB sessions always require a tap. For a fresh standalone budget use
`--standalone --fund --mode trivia` and optionally add `--hourly`.

## Battery mode

Install the current firmware and use the matching loader (protocol 3).
Use a compatible 3.7 V battery on the [Waveshare main battery connector](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-1.8).
Check polarity against the board documentation. The RTC backup pads cannot
power the device. Keep USB attached for setup.

**Anyone with the device can spend its balance.** Automatic boot requires
no PIN. The device uses AES-256-GCM to protect the saved record, but stores
the key in the same flash. An attacker with flash access could recover
both the Wi-Fi password and the token. Use a small budget and a trusted host.

Choose one command in the repository root.

| Goal | Command |
| --- | --- |
| Save Wi-Fi and a question for an unpaid check | `poetry run python tools/load.py --standalone` |
| Move an existing Mac budget to the board | `poetry run python tools/load.py --standalone --resume` |
| Load a fresh 1–100 credit Inference token directly | `poetry run python tools/load.py --standalone --fund` |
| Change Wi-Fi without changing the saved balance | `poetry run python tools/load.py --wifi` |
| Clear the active standalone session after exhausting its credits | `poetry run python tools/load.py --forget` |

For a handoff, stop the old loader after settlement. Enter the Mac journal
passphrase and 2.4 GHz Wi-Fi credentials privately. Type `MOVE` when ready.
The loader marks the encrypted Mac snapshot as transferred **before**
sending the token. It can no longer be spent through the Mac loader. If USB
fails before acknowledgement, restart the same board and retry the same
handoff only if it is still empty. A fresh slot prevents a stale snapshot
from replacing a loaded session. Do not reload an earlier token.

After **Saved on SmartThing**, disconnect USB and use the PWR button if
needed. The board reconnects to Wi-Fi and restores the question or latest
answer. Tap **Check offer**, then **Answer**. Tap **Why?** for each paid
follow-up. After 45 idle seconds the display dims. The first touch wakes it
without spending. No tap is required to reconnect, and manual modes never pay on startup.

Before sending payment the board commits the exact request, quote, tokens,
selection and retry key in one NVS record. **Resume purchase** repeats that purchase after
an interruption. **Check receipt** polls a pending ticket. Before enabling
another paid tap it checks change and saves the new balance, answer and next
question. An invalid record blocks spending. Avoid erasing or repartitioning
flash. Loss of the board or its current record can lose the remaining funds.
The Mac snapshot does not track subsequent change. Forgetting a session
clears the active record, not all historical flash sectors.

## Tethered USB mode


Connect the board to a trusted Mac by USB. Look for **SmartThing** on an empty board.
Tap **How to load** and **Back** to check touch. Use the repository root in
a private terminal and close other serial monitors.

### Check the price for free

```sh
poetry run python tools/load.py
```

Enter 2.4 GHz Wi-Fi details and the first question, or press Return for
the sky example. Use up to 160 printable ASCII characters. Tap **Check
offer**. The gateway receives the question and returns an HTTP 402 challenge.
**Offer verified** means the terms matched. No token is needed. The
device needs DNS, NTP and HTTPS.

### Load a budget and ask

Issue one CashuB token for 1–100 **Inference Credits** from the Clear Brazil
mint in OakGate. Other units, sats and conditional proofs are unsupported.

```sh
poetry run python tools/load.py --fund
```

1. Choose and confirm a private journal passphrase of at least 12 characters.
   Save it securely. Enter your Wi-Fi details, opening question and token
   at the prompts. Passwords and tokens are hidden. Use a trusted USB cable
   and terminal. Never put secrets on the command line or in chat.
2. Leave the terminal open. Tap **Check offer** and review the price.
   Tap **Answer** to spend one credit. Read the answer and remaining budget.
   **Next page** and **Check receipt** are free.
3. Tap **Why?** to spend one more credit. The next question asks for the
   underlying cause of the last answer, using up to its first 320 characters.
   There is no extra paid call to generate the follow-up. When the budget
   reaches zero the paid button disappears. Use a fresh token to start again.

If autodetection fails, add `--port /dev/cu.usbmodem101` using the actual
Mac port. The serial link is plaintext. The handshake is for compatibility.
Only use a trusted device and host.

## Pause and recover a tethered session

Wait for the terminal to report the settled balance, then press Ctrl-C.
To continue, restart the board and run

```sh
poetry run python tools/load.py --resume
```

Use the same passphrase and enter Wi-Fi details again. **Resume purchase**
replays an interrupted request with the original question, token, quote and
private retry key. A completed turn instead loads the remaining token and
the next question. No payment occurs until you tap. If the original offer
has changed or the gateway reports a conflict, reconcile with the operator.
Never fund a replacement purchase while one is unresolved.

The helper stores the current budget at `~/.local/state/smartthing/why.enc`.
It uses scrypt and Fernet, writes atomically and refuses to overwrite unspent
funds. Supply the same `--journal PATH` when funding and resuming a different
journal. Protect the file and passphrase. Losing either can strand funds.
Do not spend an old token or roll back to a stale journal. Only the latest
change token represents the remaining balance. The journal retains the
current question and most recent answer excerpt, never the Wi-Fi password.

## Payment boundary

The board checks the HTTPS gateway, `inference-mistral` route, Mistral Small
3.2 model through OpenRouter, mint, unit, keyset, one-credit price and
Cashu challenge. It rechecks terms before every purchase. For larger tokens, the active journal
records the offer quote before authorizing the paid request. SmartThing
checks the settled receipt and the active client verifies the returned token's asset,
proof structure and amount before making the next turn available. The last
credit follows the exact-payment path, including receipt polling when needed.
Local checks cannot prove spendability. This prototype trusts Clear402 to
return fresh change. Keep sensitive information
out of prompts. Tethered sessions use RAM on the board.

## Build and install

Choose the physical board with `flash.py`. Choose the app mode later with
`load.py`. To build and validate the firmware without opening a USB port, run

```sh
poetry run python tools/flash.py --target waveshare --build-only
poetry run python tools/flash.py --target crowpanel --build-only
```

### Update an existing SmartThing

Finish any payment, recovery or USB session first. Keep a private full flash
backup outside the repository. Never clone a funded device or load its token
onto another device. Use `poetry run pio device list` to find the USB path.
With multiple boards or a USB bridge, add `--port` and the exact path to
both tools. Run only the matching command.

```sh
poetry run python tools/flash.py --target waveshare
poetry run python tools/flash.py --target crowpanel
```

Check the reported display and port. The first confirmation restarts the
board into the bootloader, clearing RAM. The second authorizes writing after
the ESP32-S3, flash size and partition layout checks. An upgrade writes the
boot selection data and app0 only. The tool compares the recovery partition
checksum before and after writing, then checks the running display and status.
If verification fails, keep the backup and investigate before loading credits.
Restarting resets the hourly Trivia countdown.

If the write completed but startup was unverified, wait for the screen to
initialize and repeat just the USB check. Choose the matching target.

```sh
poetry run python tools/flash.py --target waveshare --verify-only
poetry run python tools/flash.py --target crowpanel --verify-only
```

This reads the running protocol, display and session status without building,
restarting or writing firmware. It cannot verify the installed image or repeat
the pre-write recovery checksum comparison. If it fails, check the USB cable
and port and close other serial monitors. Avoid repeating a first installation.

### First installation

For an unfunded factory or diagnostic board, verify the physical model and
back up the original flash first. Add `--first-install` to the matching
command above. This also installs the bootloader and partition table. Chip
and capacity alone cannot identify a panel. A recognized SmartThing, an
incompatible SmartThing layout or a nonblank recovery area stops installation.
Never use this flag to bypass a failed upgrade. Follow the CrowPanel checks below
before funding that board.

### Waveshare

The 16 MB flash / 8 MB octal PSRAM target reserves 256 KiB at `0xc90000`
for its recovery journal.

See [Waveshare board documentation](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-1.8)
and [vendor examples](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.8).
The board uses XCA9554 reset lines and 368 × 448 QSPI. The firmware
identifies V1 by FT3168 at 0x38 and V2 by CST820 at 0x15, then selects
SH8601 or CO5300 initialization. Unknown hardware disables loading.
The trust anchor is ISRG Root X1. Recheck the chain if TLS fails.

### CrowPanel first boot

1. Verify the [Elecrow 5.79″ model](https://media-cdn.elecrow.com/wiki/CrowPanel_ESP32_E-paper_5.79-inch_HMI_Display.html),
   8 MB flash and 8 MB octal PSRAM. Back up the factory flash privately before
   uploading anything. Both CrowPanel builds use `partitions-crowpanel.csv`
   with a 256 KiB session partition at `0x7b0000`. Uploading replaces the
   bootloader, partition table and app even for the hardware check.
2. The raw diagnostic upload bypasses the application safety checks.
   Use it only on an unfunded new board. With only this board attached, set `PORT` to its actual port. Run
   `poetry run pio run -e crowpanel-check -t upload --upload-port "$PORT"`.
   Check orientation, both screen halves, the center seam and all three lines
   of the poem. Verify OK, MENU, both wheel directions and EXIT. Hold OK to
   check for repeats. Check repeated partial refreshes and the periodic full
   refresh. The diagnostic deliberately does not accept loader commands.
3. Once the screen and keys work, run
   `poetry run python tools/flash.py --target crowpanel --first-install --port "$PORT"`.
   Confirm the welcome screen, then try
   `poetry run python tools/load.py --target crowpanel --port "$PORT" --standalone` on the empty
   device. Press OK for **Check offer**. Confirm the unpaid result and restart
   before considering a small test budget. Leave hourly spending off.

The driver uses [Elecrow’s SPI wiring](https://github.com/Elecrow-RD/CrowPanel-ESP32-5.79-E-paper-HMI-Display-with-272-792/blob/master/example/arduino/Examples/5.79_GPIO/spi.h)
and [key assignments](https://github.com/Elecrow-RD/CrowPanel-ESP32-5.79-E-paper-HMI-Display-with-272-792/blob/master/example/arduino/Examples/5.79_key/5.79_key.ino).
A BUSY signal cannot verify the image or the key labels. Confirm those visually
before loading credits. The 8 MB runtime check cannot prevent a wrong upload.

## Tests without funds

After building, run the helper tests and compile the host contract tests.
The offer check uses only public data. The consolidation test uses synthetic tokens.

```sh
poetry run python -m unittest discover -s tests
clang++ -std=c++17 -Iinclude -I.pio/libdeps/smartthing/ArduinoJson/src tests/blockmonitor.cpp -o .pio/check-blockmonitor && .pio/check-blockmonitor
clang++ -std=c++17 -Iinclude tests/controls.cpp -o .pio/check-controls && .pio/check-controls
clang++ -std=c++17 -Iinclude tests/modes.cpp -o .pio/check-modes && .pio/check-modes
clang++ -std=c++17 -Iinclude -I.pio/libdeps/smartthing/ArduinoJson/src tests/reserves.cpp -o .pio/check-reserves && .pio/check-reserves
clang++ -std=c++17 -Iinclude tests/credit.cpp -o .pio/check-credit
PYTHONPATH=. poetry run python tests/credit_cases.py | .pio/check-credit
clang++ -std=c++17 -Iinclude -I.pio/libdeps/smartthing/ArduinoJson/src tests/contract.cpp -o .pio/check-contract
curl -fsS 'https://compute.safebox.dev/api/terms?route=inference-mistral' > .pio/terms.json
.pio/check-contract .pio/terms.json
clang++ -std=c++17 -Iinclude -I.pio/libdeps/smartthing/ArduinoJson/src tests/brief.cpp -o .pio/check-brief && .pio/check-brief .pio/terms.json
clang++ -std=c++17 -Iinclude -I.pio/libdeps/smartthing/ArduinoJson/src tests/tender.cpp -o .pio/check-tender && .pio/check-tender .pio/terms.json
```

See [Clear402 chat payments](https://trbouma.github.io/clear402/api-reference/chat-completions/).

## Waveshare POS

This dedicated 1.8-inch AMOLED firmware collects **one Clear Brazil Inference
Credit per sale**. Its only application server is
[Clear Brazil](https://brazil-mint.safebox.dev). It uses the local network
for Wi-Fi and DNS. It advertises a read-only payment request over Bluetooth
while the QR is active. It has no AI client, Nostr client, external time
server or automatic purchases.

### Install and provision

On an idle Waveshare running SmartThing, finish any pending payments first.
Check the display and port at both prompts. The POS uses its own encrypted
storage namespace in the same SmartThing partition. The standard app's
balance stays separate.

```sh
poetry run python tools/flash.py --target waveshare --pos
poetry run python tools/pos.py --reuse-wifi
# After restart
poetry run python tools/pos.py --probe
```

Use `--setup` instead of `--reuse-wifi` to enter a new 2.4 GHz network.
Use `--port` with the USB device path when multiple boards are attached.
The Mac sets the initial clock for TLS. The POS uses the mint's HTTPS Date
header to update it. After a long power-off or a certificate renewal, run
setup again if the saved time is too old for TLS. Setup preserves saved
payments. Run `poetry run python tools/pos.py` to check the stored count,
Wi-Fi and pending status without exporting tokens.

### Collect one credit

1. Tap **Request 1 credit**. The device saves a random retry key and a
   private claim credential before asking for a quote. It checks the QR's
   recipient, relay, credit identity, amount and quote ID before display.
2. In OakGate Wallet 0.10 on Android 12 or later, choose **Scan → Scan via
   Bluetooth**. Compare the eight characters on the phone and POS. Cancel
   if they differ. Tap **Codes match · Review** to recheck the request.
   The camera can scan the same QR if Bluetooth is unavailable.
3. Check the countdown and approve **1 Clear Brazil Inference Credit** once
   in OakGate. Both methods use the same five-minute quote. The POS checks
   status every five seconds after the preceding request completes.
4. Wait for **Payment received** and check that the count increased by one.
   Another tap starts the next sale. No funds move automatically.

The Bluetooth service ending in `970` has one read-only characteristic
ending in `971`. The 20-byte value contains the 16-byte public quote ID
and four-byte big-endian expiry. The wallet reconstructs the one-credit
request using the same fixed Clear Brazil profile. Compare the first eight
hex characters of the QR text’s SHA-256 digest on both displays. This is
a check against choosing the wrong nearby request. Nearby readers can see
the public request. The claim credential and stored tokens stay private.

The device uses `POST /v1/payment/quote`, authenticated
`GET /v1/payment/quote/{quote}` and authenticated `POST /v1/payment/claim`.
The mint handles the payment inbox. A restart resumes the same request.
A mistimed or interrupted claim can retrieve the same token again. The
device checks each proof against the existing receipts and saves the new
token and removal of the pending request together. Never pay a second
time after an interruption. Reconcile an unexpected expiry with the payer.

### Sweep Credits to OakGate

Use the updated POS firmware, Android Wallet 0.11 and a matching OakGate
server. Keep both devices online. Anyone holding the POS can initiate a
sweep. There is no operator PIN or permanent wallet pairing.

1. With no sale pending and at least one credit saved, tap **Sweep Credits**.
   The POS checks all receipts at Clear Brazil before advertising.
2. In OakGate choose **Receive → Receive via Bluetooth → Connect to SmartThing**.
   Check the amount and compare the 16 characters on both screens.
3. If they match, tap **Codes match - Send all** on the POS, then **Codes
   match · Receive** on the phone. Return to OakGate to check the deposit.
   Cancel before Send if the codes differ.
4. The phone receives the encrypted batch. OakGate validates every one-credit
   token and submits the proofs together for one recoverable wallet swap.
   **Proofs spent** means Clear Brazil confirmed that every input was spent.
   Only OakGate can confirm which wallet received the credits.

The POS uses only Clear Brazil over HTTPS. It posts public proof IDs to
`/v1/checkstate`. It never clears a receipt based on a Bluetooth read.
After Send the POS holds the whole batch for the original collection ticket,
even after a restart. New sales pause. Allow up to two minutes for automatic
checks. If interrupted, first reopen Receive via Bluetooth in the same wallet
to finish a cached delivery. Use **Check mint** to check again or **Resume
Sweep** for the same ticket if the phone needs another transfer. Missing,
mixed and pending results keep the receipts. If the original ticket is lost
or the balance disagrees, preserve both devices and investigate before retrying.

**Pilot limits.** Each receipt is a bearer token. The POS stops at 32
receipts or the storage safety limit. The encryption key lives on the device, so protect
it from physical access. Erasing the partition can destroy the credits.
To resume the original app when the POS is idle, run the standard
`poetry run python tools/flash.py --target waveshare` upgrade. Reinstall
with `--pos` to access the saved count again.

## Payment connections

In the standard firmware, both boards use [Clear402](https://compute.safebox.dev) for online payments.
The mint URL, unit and keyset in the firmware identify which credits the
board accepts. They never select a network destination.

| Action | Clear402 path |
| --- | --- |
| Discover funding terms | `GET /info` |
| Request a one-credit QR on CrowPanel | `POST /v1/funding/quote` |
| Monitor the saved request | `GET /v1/funding/quote/{quote}` |
| Collect the paid token | `POST /v1/funding/claim` |
| Prepare one Float credit | `POST /v1/funding/split` |
| Check proof IDs during recovery | `POST /v1/funding/checkstate` |

Inference and briefing purchases still use their existing Clear402 endpoints
and save verified change directly. There is no extra refresh or swap.
Bluetooth transfers stay local. For Float delivery confirmation the panel
sends OakGate only the ticket and encrypted packet digest. Block Monitor
continues to fetch public Bitcoin data independently.

Clear402 sees the token during a split. An interrupted split retains the
same input and retry key, including a split saved by earlier firmware.
Resume within the original 24-hour window. If the gateway is unavailable,
keep the pending payment and restore connectivity. The board has no direct
mint fallback.

## One-credit QR top-up on CrowPanel (prototype)

This is an incoming payment to the device. The Float gives a credit in
the opposite direction. If the panel cannot obtain a valid request,
it shows **QR unavailable**. Bluetooth remains available until a QR
request is saved.

1. On an idle, Wi-Fi provisioned standalone CrowPanel press **MENU**.
   **OK** starts Bluetooth as before. **NEXT** requests **one Clear Brazil
   Inference Credit** when there is room and no conflicting payment.
2. When a QR appears, use **Scan** in OakGate. Check the amount, mint and
   credit program and approve once. The public QR contains the payment
   request. The private claim credential stays on the board.
3. Wait for confirmation. **EXIT** hides the QR without cancelling it.
   The device monitors the same request until Clear402 confirms settlement
   or expiry. Scheduled turns and other top-ups pause during this time.
4. After a successful claim the board restarts. Check the total with
   **MENU**. The credit becomes a reserve when already funded or the
   active token when empty. It does not increase the Float giveaway budget.

A pending QR uses encrypted session envelope 7. Keep the device on its
configured Wi-Fi. After an interruption it checks the saved quote and
retries the same claim. Do not pay again, erase storage or downgrade
firmware while a request is unresolved. An e-paper image can remain visible
without power. Scan only a fresh request on a powered display.

The pilot pins the Clear Brazil receiver, relay, canonical single-use
request format and credit identity. A different mint profile requires
review. Only the public request goes on screen. Clear402 and Clear handle
the incoming token. Physical extraction of device flash remains a risk.

## Top up from OakGate over Bluetooth

The Android wallet 0.7 pilot can deliver one already-issued Clear Brazil
Inference token (1–100 credits) to a Wi-Fi provisioned standalone board.
This also works with Chatterbox on both displays. Keep the phone and board in sight.

1. In OakGate use **Issue Token** with Inference Credits.
   Issuance withdraws the credits even if delivery is cancelled. Keep the
   issued token page open. Do not copy or spend the same token elsewhere.
2. Wake the board and tap **Top up** (CrowPanel **MENU**) to inspect active credits, reserve
   credits, the combined total and the number of queued tokens. Tap
   **Receive via Bluetooth** (CrowPanel **OK**). During a payment or recovery the header
   control is dimmed. Finish the payment first.
3. Choose **Send via Bluetooth** on the issued token page, grant Nearby
   devices access, and compare all 16 characters. Cancel on any mismatch.
4. Confirm on the phone. Check the amount and eight-character receipt on
   both screens. Select **Accept credits** (CrowPanel **OK**) only if both match.
5. Wait for **Credits saved** and the restart. Check the total balance.
   If the connection drops, check the board before doing anything with the
   original. A missing phone receipt does not prove that the transfer failed.

The two-minute receive window pauses Wi-Fi and automatic spending. The
board restarts after receipt, cancellation or timeout. The current mode,
Wi-Fi, next prompt and hourly preference survive. A refill at zero becomes
the active token. Otherwise each refill joins the back of the queue.
If the active token is spent alone and runs out, the oldest reserve becomes
active in the same encrypted checkpoint. The total includes every stored token.

### Consolidation during a purchase

When Clear402 advertises multi-token change, the board sends the active
token first and adds reserves in queue order. Each token must fit the
remaining value and header limits. Oversized reserves stay in place and
later smaller ones may still fit. For example, 75 active credits and a
50-credit reserve buy a one-credit answer and become **one active token
worth 124 credits**. A top-up or restart alone never buys an answer.

Each Bluetooth top-up or new USB load remains limited to **100 credits**.
The board can save larger change and use it again after a restart. Keep
this firmware or newer while the active token exceeds 100 credits.

One payment can combine up to **1,000 Inference Credits** across at most
nine tokens and 8,192 header bytes, including commas. Lower advertised
limits take precedence. If batching is unavailable
or no reserve fits, the active token pays alone. Tethered USB sessions
keep using the Mac journal and one token. A one-credit payment without
reserves still supports receipt polling.

The encrypted record pins the selected reserve positions before transmission.
A pending batch uses journal version 3 so older firmware cannot replay only
part of it. Retries rebuild the same ordered header and require the original
quote. If the offer can no longer accept that selection, payment pauses.
Never retry a subset manually. After settlement, SmartThing validates the
single change token against the combined amount, asset and held proofs.
One checkpoint replaces the active token, removes only submitted reserves
and returns the record to version 2. A failed save leaves the stored
purchase available for recovery.

Up to eight reserve tokens can wait, subject to a combined 8,192 encoded
bytes. Larger tokens can fill storage sooner. When full, **Top up** still
shows balances. If a token will not fit, keep it in OakGate until room is
available. Existing single reserves load automatically. Idle queues use
journal version 2. Do not downgrade or erase a funded board. The partition layout is unchanged.

USB loading still requires an exhausted balance.

A receipt confirms local storage and format checks only. The mint determines
spendability later. Accept only your own freshly issued tokens. OakGate
retains its encrypted copy until you explicitly remove it. After confirming
delivery, remove that copy to reduce accidental reuse. The receiver remembers
the most recent refill digest and checks for proofs already held in the
active token or queue. It cannot detect all previously spent proofs.

Run the additional framing checks with
`clang++ -std=c++17 -Iinclude tests/refill.cpp -o .pio/check-refill && .pio/check-refill`.

### Recover a rejected batch with a spent token

If a combined purchase shows **Needs review**, leave the credits in place.
Check the provider for an outstanding purchase first. Restart the board
into **Recover** and leave **Resume purchase** untouched. Connect USB and
keep Wi-Fi available. Use the matching target (`waveshare` or `crowpanel`).

```sh
# Review only
poetry run python tools/recover.py --target waveshare
# Review again and explicitly confirm within two minutes
poetry run python tools/recover.py --target waveshare --apply
```

Use `--port` to select a specific board. For older firmware missing these
commands, install the recovery build once with
`poetry run python tools/flash.py --target waveshare --recovery-upgrade`
only on the suspended **Recover** screen with reserves. This preserves
the partition and verifies its checksum. Never use `--first-install` here.

The board sends public proof IDs to Clear402 over HTTPS. Clear402 and
Clear Brazil can link IDs checked together. No bearer tokens go to the Mac
or into this status check. Above 128 IDs, the board checks multiple pages
twice and requires consistent results before allowing recovery.
Recovery requires both a fully spent token and a fully unspent token among
the submitted inputs. An atomic swap cannot have consumed that combination.
Any pending, partially spent, unknown or incomplete result, or a spent
unsubmitted reserve, blocks recovery. Single payments, receipt polling and
all-spent batches keep their original recovery paths.

After confirmation the board checks again, archives the latest rejected
session in encrypted storage, then saves the retained tokens with a fresh
request key. The next successful recovery replaces that archive. Forgetting
the device session removes it. If interrupted, restart and verify balances
before acting. A saved pending request stays recoverable until the new
checkpoint commits. Recovery itself never buys an answer or swaps credits.

For example, 86 active credits plus reserves of 16 spent and 32 unspent
leave 118 credits available. A later one-credit purchase can consolidate
the two good tokens into 117 credits of change.

## Documentation

The visitor site lives in `website/`. Technical milestones live in `docs/`.
Install the optional documentation tools alongside the firmware tools and
preview the site locally.

```sh
poetry install --with docs
poetry run mkdocs build --strict
poetry run mkdocs serve
```

GitHub Actions checks pull requests and publishes the site to GitHub Pages
from `main`. The workflow builds documentation only.
