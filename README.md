# SmartThing

Buy one short LLM answer from a Waveshare ESP32-S3-Touch-AMOLED-1.8 using
one Clear Brazil Inference Credit. The Mac provisions the device over USB.
The ESP32 makes the HTTPS requests itself, without an agent harness, an
on-device wallet or a provider API key.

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

1. Power the board by USB. Look for **Ask an LLM**. Tap **How to load**,
   then **Back** to check the touch panel. The footer shows the detected
   hardware revision.
2. With this directory open in a private Mac terminal, run the unpaid test.
   Close any other serial monitor first.

   ```sh
   poetry run python tools/load.py
   ```

3. Enter a 2.4 GHz network name and password. Press Return for the example
   question or enter up to 160 printable ASCII characters. The password
   prompt hides input. The device needs Internet access, DNS, NTP and HTTPS.
4. Tap **Check offer**. **Offer verified** means the board contacted
   Clear402 and matched the current terms and HTTP 402 challenge. This
   check sends your question to the gateway without a token. It buys nothing.
5. For a paid test, issue **exactly 1 Inference Credit** in OakGate using
   the Clear Brazil mint. Save a private copy of the original token and
   question for recovery. Run the loader again with funding enabled.

   ```sh
   poetry run python tools/load.py --fund
   ```

6. Paste the cashuB token at the hidden prompt. Tap **Check offer**,
   read the question and price, lift your finger, then tap **Pay 1 credit
   and ask**. This sends the question to Mistral Small 3.2 through
   OpenRouter. Keep power connected until **Answer** appears. Longer
   answers have a **Next page** button. A new question needs a new token.

If autodetection fails, add `--port /dev/cu.usbmodem101` using the actual
port on your Mac. Never put the token or password on the command line.
Treat the USB host and board as trusted. The serial link is plaintext and
the device handshake is a compatibility check, not authentication.

## Payment boundary and recovery

The device pins `https://compute.safebox.dev`, the `inference-mistral`
route, the full model ID, price, mint, unit, keyset and Cashu challenge.
The helper checks the token locally. Only settlement establishes value.
Other credits, sats, conditional proofs and change are outside this first demo.
The question includes a fixed request for a short plain ASCII answer.

The board checks the offer again immediately before submitting the token
in the X-Cashu header. It follows no redirects. An early answer stays in
memory until the settlement ticket confirms payment. **Check receipt**
only polls the ticket. **Retry same request** repeats the original request
using Clear402's deterministic exact-payment retry key. Never replace an
uncertain payment with a new token. For a conflict or a review state,
reconcile the original transaction with the gateway operator.

The app keeps credentials and payment state in RAM. It disables Wi-Fi
credential persistence and omits a flash crash dump partition. Resetting
loses the session. If interrupted, use the same firmware, original token
and identical question to resume with unchanged terms. Avoid sharing
secrets in prompts or screenshots. The board does not provide secure
custody, hardware authentication or a durable payment journal.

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
