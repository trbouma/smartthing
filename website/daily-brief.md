---
title: World Brief
description: Three scheduled geopolitical briefings a day on the CrowPanel e-paper display, plus a fresh update on demand.
---

# World Brief

The CrowPanel edition of SmartThing can buy a short geopolitical briefing
from Clear402 at **6 AM, noon and 6 PM**. Press **OK** for **Brief Now**
and confirm to buy a **GDELT** headline briefing. **EXIT** cancels the review.
Both editions cost one credit.

| When | What appears |
| --- | --- |
| Scheduled news, including Daily Mix | Standard World Brief from the past 24 hours of reporting, summarized by Mistral Small |
| Brief Now | Headlines observed by [The GDELT Project](https://www.gdeltproject.org/) in the past 30 minutes, summarized by NVIDIA Nemotron |

Look for **GDELT** beside the UTC time. The time shows when Clear402
checked the headlines. A headline can describe an older event. If no
GDELT offer is available, the panel keeps the current screen and skips
payment. The next scheduled turn stays in place.

**Live CrowPanel test.** Two GDELT requests left the 10:10 AM scheduled
World Brief in place. All three purchases settled at one credit each.
[Read the pilot results](milestone-004.md#what-happened-on-the-crowpanel).

## Daily Mix

Prefer something different every ten minutes? Choose **Daily Mix** with
`--mode brief --brief-10m`. A moment in history gives way to live news,
a word of encouragement, a line of poetry, a household tip and the latest Bitcoin block statistics.
The four local collections have 16 entries each and repeat after a full
rotation. The news turn uses Clear402 once every hour at one credit
per edition. **Brief Now** still buys a separate update.

### A fresh morning collection

Add `--daily-collection` to Daily Mix for **one extra credit at 6:05 AM**.
The CrowPanel buys 64 cards from Clear402 and alternates them with the
built-in collection. Each morning's selection differs from yesterday's.
The catalogue is curated, so a favourite may return on a later day.

If the board misses the morning update, it keeps the previous collection
or uses the built-in cards. The live news schedule stays the same.
A full 24 hours costs up to 25 credits with this option, before extra
Brief Now purchases. The option is off by default.

## A briefing at a glance

An illustrative screen with fictional events follows. Each development
gets a line for what changed and a line for its impact. The reporting
cutoff uses UTC. The next purchase uses your selected schedule zone.

```text
WORLD BRIEF    2026-12-22 11:00 UTC                MENU  Top up
North Strait - Ferry talks resume Friday.
Impact: No reopening date is agreed.
East Harbour - Customs expands ship inspections.
Impact: Perishable cargo faces longer delays.
South Coast - Parliament votes on fuel aid tomorrow.
Impact: Winter ferry funding remains uncertain.
Next: 12:00 Toronto
7 credits left                    OK  Brief Now - 1 credit
Active 7  Reserve 0
```

For the scheduled edition, Clear402 checks recent RSS reports and asks Mistral Small for up to three
developments in 60 words. The device checks citation IDs and leaves
article links off the display. Coverage depends on what has been
published. The impact lines are AI analysis.

## What does a day cost?

Each purchase costs **one Clear Brazil Inference Credit**. The schedule
defaults to Toronto local time, including daylight-saving changes.
UTC is also available. A manual purchase leaves the schedule intact.

| Time | Action | Credits left |
| --- | --- | ---: |
| 6 AM | Morning edition, starting with ten credits | 9 |
| 11:55 AM | Confirm Brief Now | 8 |
| Noon | A separate edition, even if the news is unchanged | 7 |
| 6 PM | Evening edition | 6 |

Press **MENU** to see the balance and top up from OakGate. The schedule
resumes once funded. Switch to a manual mode to stop automatic spending.

## If something interrupts a purchase

Keep the board powered and on Wi-Fi. Without fresh reporting, a reliable
clock or sufficient credits, SmartThing skips the slot. It does not buy
missed editions in bulk. The last saved brief retains its original cutoff.

If payment is uncertain, use **Resume purchase** to recover the same
edition. New purchases pause until the payment is resolved. Keep the
device's storage intact. E-paper can retain an image after power loss,
so check the date before relying on the display.

[Set up the CrowPanel](https://github.com/trbouma/smartthing#world-brief-on-crowpanel) · [How Clear402 prepares a briefing](https://trbouma.github.io/clear402/milestone-012/)
