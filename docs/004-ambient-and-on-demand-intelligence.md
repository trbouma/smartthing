# 004 — Ambient and On-Demand Intelligence

**24 December 2026 · Live CrowPanel pilot · Daily Mix and World Brief**

[Visitor overview](../website/milestone-004.md) · [001 — Funded Things](001-funded-things.md) · [002 — Application Architecture](002-smartthing-application-architecture.md) · [World Brief setup](../README.md#world-brief-on-crowpanel)

A person reading a poem on a kitchen display hears that a port has closed.
They want a quick picture of world events. They press **OK**, review the
one-credit price and confirm **Brief Now**. A short briefing takes the
place of the poem. At the next scheduled change, the display moves on
to a household tip.

**The person can interrupt the display without taking over its schedule.**
One prepaid balance supports both the routine the owner chose and a
purchase a reader decides to make in the moment.

## Two ways to use an allowance

**Ambient intelligence** means the display chooses what to present next
within a schedule the owner has selected. Daily Mix advances at ten-minute
clock boundaries through history, World Brief, encouragement, poetry,
a household tip and Block Monitor. It can show a stored card without contacting a model.
Every sixth turn is a scheduled news purchase.

**On-demand intelligence** means a person can request an extra edition.
On a funded board, **OK** checks the offer. A second **OK** confirms
payment. **EXIT** cancels the review. The request buys a general World
Brief. It does not ask a question about the port or guarantee that the
closure will appear.

| Event | Clear Brazil Inference Credits | Effect on the schedule |
| --- | ---: | --- |
| Display a built-in or saved card | 0 | Advance one scheduled turn |
| Fetch the latest Bitcoin block statistics | 0 | Advance one scheduled turn |
| Buy scheduled news in Daily Mix | 1 | Use the news turn |
| Buy the optional 64-card collection at 06:05 local time | 1 | Refresh the supply of cards independently |
| Confirm Brief Now for the GDELT edition | 1 | Keep the next scheduled turn |

For example, a manual purchase at 09:37 can leave just three minutes to
read before the 09:40 turn. If that turn is news, it can cost another
credit even when the headlines are unchanged. The review shows the next
slot so the reader can decide whether to wait.

Daily Mix can spend up to 24 credits on scheduled news in 24 hours.
Allow one more for the morning collection and one for each confirmed
extra edition. The default World Brief schedule remains a separate choice
at 06:00, noon and 18:00. The owner can switch to a manual app to stop
scheduled purchases.

## What belongs on each side

The **CrowPanel** keeps the clock, rotation position, most recent brief
and spending state. Its encrypted journal records the exact purchase
before the device submits payment. If the outcome is uncertain, new
purchases pause. **Resume purchase** uses the original edition, tender,
retry key and applicable change quote.

**Clear402** offers two World Brief editions and a card collection. Scheduled news uses
recent RSS reports and Mistral Small to produce up to three developments
and their possible implications in 60 words. The UTC cutoff identifies
the reporting snapshot. A new purchase may draw on the same reports.
The Daily Mix collection supplies 16 entries in each of four non-news
categories from an editorial catalogue. Consecutive daily selections
share no cards, though entries can recur later.

The board alternates downloaded cards with built-in cards. It stages a
new collection in a separate cache slot before saving the slot selection
and change together. A missed morning leaves the previous collection
available. With a synchronized clock, local cards can continue after the
allowance runs out. A Bluetooth top-up from OakGate restores purchasing
power.

## Live test — 24 December 2026

**Two on-demand purchases left the next scheduled news turn in place.**
The funded CrowPanel was running Daily Mix. Clear402 recorded two
GDELT editions through Brief Now, followed by the standard World Brief
on the 10:10 Toronto news turn.

| Reporting cutoff (Toronto, EST) | Request | OpenRouter model | Developments | Credits charged |
| --- | --- | --- | ---: | ---: |
| 09:58:36 | Brief Now · GDELT | NVIDIA Nemotron 3.5 Super VL | 2 | 1 |
| 10:00:50 | Brief Now · GDELT | NVIDIA Nemotron 3.5 Super VL | 2 | 1 |
| 10:10:05 | Scheduled · Standard | Mistral Small 3.2 | 1 | 1 |

Each GDELT edition cited two sources. The standard edition cited one.
For all three purchases, the model in the saved response matched the
dispatch record. Each had a settlement event and no pending answer.
Clear402 charged **three Clear Brazil Inference Credits in total**.

The times above identify the reporting snapshots. They establish the
order of editions and which service handled each one. They do not measure
button-to-display latency or how long each brief remained on screen.

### Earlier recovery test

A funded CrowPanel requested a scheduled World Brief. After an interruption,
the operator selected **Resume purchase** and the news appeared. Clear402
recorded one charge. The device went from 99 active credits plus one in
reserve to 99 active credits and no reserve. The cause of the interruption
remains open.

The morning collection is enabled on the pilot. The firmware accepted the
live unpaid offer, and local tests covered recovery after a date change.
The first paid morning collection remains a separate field check.

## Fresher coverage at one credit

Each edition costs **one Inference Credit**. The CrowPanel uses
`world-brief` for every scheduled news turn and `world-brief-gdelt` for
**Brief Now**. The latter uses NVIDIA Nemotron on OpenRouter’s free tier
to summarize headlines observed by [The GDELT Project](https://www.gdeltproject.org/)
in the last 30 minutes. The model sees headline text and source metadata.
It cannot check the articles behind the headlines.

Confirmation keeps the reviewed edition ID. A new GDELT purchase uses a
version 6 journal envelope until settlement or a definitive refusal. An
older pending World Brief still uses its original Mistral route. The board
never substitutes a different edition when a provider is unavailable.

Clear402 already checks RSS feeds when preparing an offer and can reuse
a snapshot for 30 seconds. It selects reports from the preceding 24 hours
and sends titles and short excerpts to Mistral Small for summarization.
A new purchase can yield familiar headlines. The cutoff records when
Clear402 collected the reports, not when each event happened.

For broader coverage, add a server-side Atom reader alongside RSS.
The [UK Foreign Office news feed](https://www.gov.uk/search/news-and-communications.atom?organisations%5B%5D=foreign-commonwealth-development-office)
is one candidate for official diplomatic announcements. Most GOV.UK
material is available under the [Open Government Licence](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).
Follow [GOV.UK reuse terms](https://www.gov.uk/help/terms-conditions),
exclude third-party exceptions and credit eligible sources. Treat official
statements as the issuing government's account. Retain independent sources.

For each offer, prioritize recent developments, group duplicate reports
and distinguish publication times from subsequent edits. Preserve the
reviewed snapshot and original receipt for retries. If no usable reports
are available, decline the purchase. A feed update alone never authorizes
spending. Coverage depends on publication timing and cannot guarantee
that a particular breaking event will appear.
