# SmartThing · Infinite Why

Ask a question on a Waveshare ESP32-S3-Touch-AMOLED-1.8, then tap **Why?**
to explore the cause behind each answer. Each paid tap buys one Clear402
chat completion with one Clear Brazil Inference Credit. A 100-credit token
can fund up to 100 settled answers at this price. Nothing runs automatically.

The ESP32 connects to Clear402 over Wi-Fi. The Mac loads the board over USB
and keeps an encrypted recovery journal. Keep the loader running while you
use the device. The ESP32 needs no model provider account or API key.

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

## Try it on a flashed board

Connect the board to a trusted Mac by USB. Look for **Infinite Why**.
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

## Pause and recover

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
Cashu challenge. It rechecks terms on paid taps. For larger tokens, the Mac
records the offer quote before authorizing the paid request. SmartThing
checks the settled receipt and the Mac verifies the returned token's asset,
proof structure and amount before making the next turn available. The last
credit follows the exact-payment path, including receipt polling when needed.
Local checks cannot prove spendability. This prototype trusts Clear402 to
return fresh change and requires a connected Mac. Keep sensitive information
out of prompts. Tokens and credentials live in RAM on the board.

## Build and install

After the Poetry setup, compile the firmware without writing to the board.

```sh
poetry run pio run
```

Before replacing firmware, verify the correct USB port and preserve a
private full flash backup. This 16 MB flash / 8 MB octal PSRAM target
uses a custom partition table. Upload replaces the bootloader, partition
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
clang++ -std=c++17 -Iinclude -I.pio/libdeps/smartthing/ArduinoJson/src tests/contract.cpp -o .pio/check-contract
curl -fsS 'https://compute.safebox.dev/api/terms?route=inference-mistral' > .pio/terms.json
.pio/check-contract .pio/terms.json
```

See [Clear402 chat payments](https://trbouma.github.io/clear402/api-reference/chat-completions/).
