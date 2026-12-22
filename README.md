# SmartThing · Infinite Why, Infinite Haiku and Random Trivia

Ask a question on a Waveshare ESP32-S3-Touch-AMOLED-1.8, then tap **Why?**
to explore the cause behind each answer. Or give **Infinite Haiku** an opening
image and tap **Next haiku** to carry one image from the previous poem into
a new scene. Each result shows the remaining credits, including zero.

Each paid tap buys one Clear402
chat completion with one Clear Brazil Inference Credit. A 100-credit token
can fund up to 100 settled answers at this price. Only standalone Random Trivia with the explicit `--hourly` option can spend automatically.

The ESP32 connects directly to Clear402 over Wi-Fi. After a one-time USB
setup, standalone mode keeps the latest Cashu token and conversation state
on the board. The original USB mode keeps an encrypted journal on the Mac.
Neither mode needs a provider API key on the board.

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

## Choose a mode

With an idle standalone board connected by USB, run one of these commands
from the repository root. Switching starts a fresh chain and replaces the last
response. Wi-Fi and the current credit balance stay on the board.

```sh
poetry run python tools/load.py --switch --mode haiku
poetry run python tools/load.py --switch --mode why
```

Enter an opening image or question. Return chooses the default, “The first
snow of winter” for Haiku. Tap **Check offer**, then **Write haiku** or
**Answer** to buy the first response. Each subsequent paid tap costs one
credit. Haiku requests three lines in a 5–7–5 pattern. The model may vary
the form. Longer responses can be paged through at no extra charge.

For a new budget, add `--mode haiku` or `--mode why` to `--fund` with or
without `--standalone`. New sessions default to Why. Use `--resume` without
a mode for a Mac journal. The board and journal remember the mode, and older
sessions resume in Why. Finish any pending payment before switching.
A switch does not require a new token or make a paid request.

## Random Trivia

SmartThing picks a random topic and asks for a short, surprising fact.
AI-generated facts can be inaccurate. On an idle, funded standalone device,
enable automatic refresh over USB with

```sh
poetry run python tools/load.py --switch --mode trivia --hourly
```

**Each idle hour costs one Inference Credit, up to 24 automatic purchases
per day, until the loaded balance runs out.** Manual purchases cost one
additional credit each. Tap **Check offer**, then **Get fact** for the first
fact now, or wait an hour. Tap **Next fact** to request another one.

Every touch (including waking the display), settled result or restart starts
a fresh hour. The schedule survives power loss. Missed hours never accumulate.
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
without spending. No tap is required to reconnect, and startup never pays.

Before sending payment the board commits the exact request, quote, token and
retry key in one NVS record. **Resume purchase** repeats that purchase after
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

After the Poetry setup, compile the firmware without writing to the board.

```sh
poetry run pio run
```

Before replacing firmware, verify the correct USB port and preserve a
private full flash backup. This 16 MB flash / 8 MB octal PSRAM target
uses a custom partition table. The journal occupies 256 KiB at 0xc90000. Upload replaces the bootloader, partition
table and application. Keep the flash backup outside the repository.

```sh
poetry run pio run -t upload --upload-port /dev/cu.usbmodem101
```

See [Waveshare board documentation](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-1.8)
and [vendor examples](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.8).
The board uses XCA9554 reset lines and 368 × 448 QSPI. The firmware
identifies V1 by FT3168 at 0x38 and V2 by CST820 at 0x15, then selects
SH8601 or CO5300 initialization. Unknown hardware disables loading.
The trust anchor is ISRG Root X1. Recheck the chain if TLS fails.

## Tests without funds

After building, run the helper tests and compile the host contract tests.
The last two commands check the current offer using only public data.

```sh
poetry run python -m unittest discover -s tests
clang++ -std=c++17 -Iinclude tests/modes.cpp -o .pio/check-modes && .pio/check-modes
clang++ -std=c++17 -Iinclude -I.pio/libdeps/smartthing/ArduinoJson/src tests/reserves.cpp -o .pio/check-reserves && .pio/check-reserves
clang++ -std=c++17 -Iinclude tests/credit.cpp -o .pio/check-credit
PYTHONPATH=. poetry run python tests/credit_cases.py | .pio/check-credit
clang++ -std=c++17 -Iinclude -I.pio/libdeps/smartthing/ArduinoJson/src tests/contract.cpp -o .pio/check-contract
curl -fsS 'https://compute.safebox.dev/api/terms?route=inference-mistral' > .pio/terms.json
.pio/check-contract .pio/terms.json
```

See [Clear402 chat payments](https://trbouma.github.io/clear402/api-reference/chat-completions/).

## Top up from OakGate over Bluetooth

The Android wallet 0.7 pilot can deliver one already-issued Clear Brazil
Inference token (1–100 credits) to a Wi-Fi provisioned standalone board.
This works with Why, Haiku and Trivia. Keep the phone and board in sight.

1. In OakGate use **Send payment → Issue token** with Inference Credits.
   Issuance withdraws the credits even if delivery is cancelled. Keep the
   issued token page open. Do not copy or spend the same token elsewhere.
2. Wake the board and tap **Top up** to inspect active credits, reserve
   credits, the combined total and the number of queued tokens. Tap
   **Receive via Bluetooth**. During a payment or recovery the header
   control is dimmed. Finish the payment first.
3. Choose **Send via Bluetooth** on the issued token page, grant Nearby
   devices access, and compare all 16 characters. Cancel on any mismatch.
4. Confirm on the phone. Check the amount and eight-character receipt on
   both screens. Tap **Accept credits** on the board only if both match.
5. Wait for **Credits saved** and the restart. Check the total balance.
   If the connection drops, check the board before doing anything with the
   original. A missing phone receipt does not prove that the transfer failed.

The two-minute receive window pauses Wi-Fi and automatic spending. The
board restarts after receipt, cancellation or timeout. The current mode,
Wi-Fi, next prompt and hourly preference survive. A refill at zero becomes
the active token. Otherwise each refill joins the back of the queue.
The oldest reserve becomes active when the final credit settles, in the same
encrypted checkpoint. The displayed total includes every stored token.
Each request tenders only the active token.

Up to eight reserve tokens can wait, subject to a combined 8,192 encoded
bytes. Larger tokens can fill storage sooner. When full, **Top up** still
shows balances. If a token will not fit, keep it in OakGate until room is
available. Existing single reserves load automatically. The next save with a
queue uses journal version 2, which older firmware cannot open. Do not
downgrade or erase a funded board. The partition layout is unchanged.

USB loading still requires an exhausted balance.

A receipt confirms local storage and format checks only. The mint determines
spendability later. Accept only your own freshly issued tokens. OakGate
retains its encrypted copy until you explicitly remove it. After confirming
delivery, remove that copy to reduce accidental reuse. The receiver remembers
the most recent refill digest and checks for proofs already held in the
active token or queue. It cannot detect all previously spent proofs.

Run the additional framing checks with
`clang++ -std=c++17 -Iinclude tests/refill.cpp -o .pio/check-refill && .pio/check-refill`.
