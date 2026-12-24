---
description: Follow a SmartThing app from C++ on a laptop to a working ESP32 display, and see how to switch apps while keeping the same credit balance.
---

# 002 — SmartThing Application Architecture

**22 December 2026 · Inside the prototype**

Imagine a pocket display that writes a haiku over breakfast and tracks
Bitcoin blocks for the rest of the day. If you started with ten credits
and bought one poem, you would still have nine after an afternoon of
block updates. Both apps live on the device. Only the poem costs a credit.

## How an app reaches the screen

<div class="steps" markdown>
<div markdown>

### 01 &nbsp; Develop

A developer writes the app in C++. For Block Monitor, the code asks for
the latest block every ten minutes, picks out a few statistics and arranges
them on the screen.

</div>
<div markdown>

### 02 &nbsp; Compile

On the computer, PlatformIO translates the code into instructions the
ESP32 can execute. It combines the apps with the code for the chosen
screen and controls. The resulting file is called firmware.

</div>
<div markdown>

### 03 &nbsp; Flash

The computer writes the firmware into the board’s permanent memory over
USB. This is called flashing. After a restart, the device runs the new
software and remembers it when power is removed.

</div>
</div>

## One device, several apps

The Waveshare has a small colour touchscreen. The CrowPanel has a wide
e-paper display with buttons and a wheel. Each gets a firmware build
suited to its hardware. The [CrowPanel pilot](milestone-004.md) combines scheduled and on-demand briefings.

| App | What you can do | Boards | Cost |
| --- | --- | --- | --- |
| Block Monitor | See the latest Bitcoin block every ten minutes | Both | Free |
| Infinite Why | Follow an answer with another question | Both | 1 credit per answer |
| Infinite Haiku | Carry an image from one poem into the next | Both | 1 credit per poem |
| [Chatterbox](try.md#chatterbox) | Read each reply for ten minutes before the next request | Both | 1 credit per turn |
| Random Trivia | Get a fact on demand or every hour | Both | 1 credit per fact |
| [World Brief](daily-brief.md) | Read a scheduled or on-demand geopolitical briefing | CrowPanel | 1 credit per edition |

The paid apps draw from the same [allowance](milestone-001.md). They send
requests over Wi-Fi to Clear402, which connects them to an AI model.
Block Monitor goes directly to mempool.space for public data. It works
even with an empty balance.

## When do I need my computer?

**To install new software**, connect the board by USB. The `flash.py` tool
checks the selected board and asks for confirmation. During a compatible
update it checks that the separate area holding your saved session stays
unchanged. Follow the [installation and backup guide](https://github.com/trbouma/smartthing#build-and-install)
before your first installation.

**To switch apps**, use `load.py` over USB. The tool calls each app a
*mode*. On an idle Waveshare already set up for standalone use, this
command changes the screen to Block Monitor.

```sh
poetry run python tools/load.py --target waveshare --switch --mode blockmonitor
```

The switch replaces the last response and keeps your Wi-Fi settings and
remaining credits. You can change back to Haiku with `--mode haiku`.
Both apps are already installed, so there is no need to flash again.

**For everyday use**, unplug the computer. With power and Wi-Fi, a
standalone device can keep updating its screen. You can refill it from
a nearby OakGate phone over Bluetooth.

!!! note "Choose when the device can spend"
    Chatterbox waits ten minutes after displaying each reply and spends one credit per turn until paused or empty.
    Trivia buys a fact every hour only if you enable the hourly option.
    World Brief schedules purchases at 6 AM, noon and 6 PM Toronto time
    by default. Switch to Block Monitor to stop automatic purchases.

[Try SmartThing](try.md){ .md-button .md-button--primary }
[Read the technical milestone](https://github.com/trbouma/smartthing/blob/main/docs/002-smartthing-application-architecture.md){ .md-button }
