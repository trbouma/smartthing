# 002 — SmartThing Application Architecture

**22 December 2026 · Implemented prototype · ESP32-S3**

[Visitor overview](../website/milestone-002.md) · [001 — Funded Things](001-funded-things.md) · [App library](../README.md#smartthing-app-library)

## One firmware image per board

[Funded Things](001-funded-things.md) demonstrated that a device can buy an
answer, keep the change and accept a local refill. The next question was
whether several applications could use that same balance. On SmartThing,
the standalone session owns the credits. Each app is a mode of the firmware
and has access to the same device services.

There are two decisions. **At build time**, choose the display, controls and
flash layout. **At run time**, select one of the apps included in that build.
Adding a new app requires a firmware update. Selecting an existing app only
requires a configuration change over USB.

| Board target | PlatformIO environment | Display and controls | Apps in the build |
| --- | --- | --- | --- |
| `waveshare` | `smartthing` | 368 × 448 AMOLED, touch, V1 or V2 | Infinite Why, Infinite Haiku, Random Trivia, Block Monitor, Chatterbox |
| `crowpanel` | `crowpanel` | 792 × 272 e-paper, keys and wheel | Infinite Why, Infinite Haiku, Random Trivia, Block Monitor, Chatterbox, World Brief |

The separate `crowpanel-check` environment builds [a hardware diagnostic](../src/panel_check.cpp). It has no payment, provisioning or recovery functions.

## What runs where

| Location | Code | Responsibility |
| --- | --- | --- |
| Development computer | [Poetry configuration](../pyproject.toml), [PlatformIO configuration](../platformio.ini), [flash.py](../tools/flash.py) | Manage host tools, compile C++ for the ESP32-S3 and install the board image over USB. |
| Provisioning computer | [load.py](../tools/load.py), [targets.py](../tools/targets.py), [journal.py](../tools/journal.py) | Identify the running firmware, confirm the action and configure the device. In tethered mode the computer also maintains the encrypted payment journal. |
| ESP32-S3 | [main.cpp](../src/main.cpp), [panel.h](../include/panel.h), [device_store.h](../include/device_store.h) | Run the active mode, handle input, draw the screen and recover standalone state. |
| External services | [Clear402 client](../include/gateway.h), [funding client](../include/funding.h), [public block client](../include/block_feed.h) on the device | Clear402 handles inference, change, QR deposits, token splitting and proof status. OakGate confirms Bluetooth delivery. Block Monitor reads public Bitcoin data directly from mempool.space. |

In standalone mode the computer can disconnect after provisioning. The device
still needs power and Wi-Fi for network requests. Model inference runs
remotely. The device handles timing, user confirmation, request preparation,
response checks and presentation.

## How an app runs

The Arduino framework calls `setup()` at startup and `loop()` repeatedly.
Startup initializes USB, checks the display, initializes storage and restores
the saved session. An unresolved purchase takes priority over a new request.
The loop handles USB commands, display input, Bluetooth refills and scheduled
work. The active mode and session state determine which actions are allowed.

Two paths illustrate the boundary between app code and shared services.

- **Infinite Haiku** uses [modes.h](../include/modes.h) to turn the previous
  poem into a new prompt. The shared payment path checks the offer, selects
  tokens, records a pending purchase and verifies the receipt. It saves the
  response and remaining balance before the next turn.
- **Block Monitor** uses [blockmonitor.h](../include/blockmonitor.h) to
  schedule a public HTTPS request every ten minutes and parse the latest
  block. Its client takes no payment credentials. A failed refresh marks
  the previous snapshot stale. Snapshots stay in RAM, so refreshes do not
  write the payment journal.

The display interface selects [Waveshare](../include/waveshare.h) or
[CrowPanel](../include/crowpanel.h) at compile time. Each implementation
lays out the same app data for its screen and maps physical input to
[common actions](../include/controls.h). World Brief currently depends on
the wider CrowPanel layout.

## From source to flash

Poetry manages the Python environment. PlatformIO selects the ESP32-S3
toolchain, Arduino framework and target libraries. It compiles the C++
sources and links them with the framework and libraries. The resulting
application image is `.pio/build/<environment>/firmware.bin`.

Build and validate both targets without opening a USB connection.

```sh
poetry install
poetry run python tools/flash.py --target waveshare --build-only
poetry run python tools/flash.py --target crowpanel --build-only
```

For installation, follow the [backup and board instructions](../README.md#build-and-install).
The flash tool checks image headers, display markers, image sizes and the
expected partition table. During an upgrade it also checks the running
display and session status before requesting a restart. Espressif's esptool
then communicates with the bootloader to identify the chip and physical
flash capacity. The operator confirms the write separately.

| Region | Offset | First installation | Compatible upgrade |
| --- | --- | --- | --- |
| Bootloader | `0x0000` | Write | Preserve |
| Partition table | `0x8000` | Write | Verify and preserve |
| Boot selection | `0xe000` | Select app0 | Select app0 |
| Application | `0x10000` | Write app0 | Replace app0 |
| Standalone journal | [Waveshare](../partitions.csv) `0xc90000`, [CrowPanel](../partitions-crowpanel.csv) `0x7b0000` | Require blank | Preserve and compare checksums |

Both layouts reserve 256 KiB for the `smart` partition. The updater compares
its checksum before and after writing, then restarts the board and checks
the display and session status. A matching checksum establishes that the
region stayed unchanged during the write. It cannot guarantee recovery
after a later software error. The second app slot is reserved. The current
tool writes app0 directly and provides no automatic rollback.

Use `--first-install` only on a backed-up, unfunded factory or diagnostic
board. Verify the physical model yourself because chip type and capacity
cannot identify the display. If any check fails, investigate before loading
credits or attempting another write.

## Changing apps and protecting funds

A switch requires an idle standalone session. It replaces the previous
answer and mode settings, retains Wi-Fi and active and reserve tokens, and
saves the selection for the next boot. A pending payment must be resolved
first. Switching costs nothing. Selecting Chatterbox, selecting World Brief or opting into hourly
Trivia authorizes future purchases under the [documented schedules](../README.md#smartthing-app-library).

[Tender selection](../include/tender.h), [reserve handling](../include/reserves.h)
and [Bluetooth refills](../include/nearby.h) are shared. The standalone
journal uses AES-256-GCM with a locally stored key for automatic startup.
Physical possession can allow spending. Keep test budgets small and backups
private. Never clone a funded session onto another device.

## Adding the next app

1. Define its input, output, schedule and spending policy. A public data
   feed can follow Block Monitor. A paid request needs an explicit price,
   receipt checks and a recovery path.
2. Isolate parsing and scheduling in testable C++ helpers. Wire mode
   selection, startup, restore and input handling into `main.cpp`.
3. Implement each supported display layout. Advertise the capability over
   USB and teach `load.py` to reject incompatible firmware before configuration.
4. Test failed requests, restart behavior and switching with a pending
   purchase. Run the [host regressions](../README.md#tests-without-funds),
   build both targets and check the physical controls before funding.

## Evidence and limits

Both application images compiled and passed the image checks. Host tests
covered simulated USB selection and uploads, scheduling, payment recovery
and parsing a live public block response. The Waveshare payment and refill
demonstration is recorded in 001. CrowPanel hardware verification and
on-device Block Monitor checks remain pending.

Mode dispatch still lives in `main.cpp`. A common app interface, an
on-device launcher and wireless firmware updates are possible future work.
