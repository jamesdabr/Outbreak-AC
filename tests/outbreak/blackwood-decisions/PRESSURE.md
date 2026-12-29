# Blackwood CPU pressure baseline

See [method and reproduction](README.md#pressure-study) for the setup and limitations. Only the full rooms use Blackwood physics, the live Director and the full roster of CPU opponents.

Across 12 matches, 201 of 256 eligible bots came within 80 units, 138 entered the ring and 14 escaped. Boarding opened in 5 matches.

**Rogues 12 at Highway Gate** had 8 bots still trying to board with 13 seats unused. Their final distances ranged from 4.13 to 10.26 units. The largest deviation from any of their final positions over the last minute was 0.08 units.

## Blackwood rooms

Each row is a full headless match. Both human slots disconnect after the first tick. Squads has 14 CPUs with two missing from the first squad. Rogues has 30 CPUs. Each seed starts with empty rotation history. Small samples and different rosters limit comparisons.

| Room | Site | Live at 05:00 | Within 80 | Inside 32 | Best hold (s) | End hold (s) | Escaped / seats | Stalled |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Squads 11 | Rail Yard | 14 | 7 | 2 | 2.15 | 0.0 | 0 / 7 | 0 |
| Squads 12 | Highway Gate | 10 | 10 | 5 | 25.3 | 0.15 | 0 / 6 | 0 |
| Squads 13 | Rail Yard | 14 | 11 | 7 | 38.4 | 14.45 | 0 / 7 | 0 |
| Squads 14 | Helipad | 14 | 9 | 7 | 60.0 | 60.0 | 1 / 7 | 0 |
| Squads 15 | Rail Yard | 14 | 13 | 8 | 22.05 | 22.05 | 0 / 7 | 0 |
| Squads 16 | Highway Gate | 10 | 10 | 10 | 60.0 | 60.0 | 4 / 6 | 0 |
| Rogues 11 | Helipad | 30 | 17 | 9 | 35.3 | 0.0 | 0 / 15 | 0 |
| Rogues 12 | Highway Gate | 30 | 30 | 24 | 60.0 | 60.0 | 2 / 15 | 8 |
| Rogues 13 | Highway Gate | 30 | 28 | 23 | 60.0 | 60.0 | 2 / 15 | 0 |
| Rogues 14 | Rail Yard | 30 | 26 | 20 | 60.0 | 60.0 | 5 / 15 | 0 |
| Rogues 15 | Rail Yard | 30 | 19 | 11 | 40.65 | 13.2 | 0 / 15 | 0 |
| Rogues 16 | Rail Yard | 30 | 21 | 12 | 29.65 | 14.95 | 0 / 15 | 0 |

- Squads reached the ring with 39 of 76 eligible bots. Boarding opened in 2 of six rooms. 5 escaped. Infected caused 9 of 44 down events in the last phase.
- Rogues reached the ring with 99 of 180 eligible bots. Boarding opened in 3 of six rooms. 9 escaped. Infected caused 44 of 145 down events in the last phase.

Live includes downed survivors at the cutoff. Approach counts any standing one-second sample within 80 units or a confirmed entry. Ring entries are distinct CPUs from the engine’s presence events. Best hold uses those events and one-second snapshots. An empty ring pauses credit and starts losing it after ten seconds. Boarding requires a 60-second hold, then a four-unit horizontal radius and two-unit height tolerance.

A stall requires standing with movement input at all 61 samples of the final minute, never more than 0.25 map units from the last position, and at least 40 CPU reports, all “board”. This identifies a symptom. Position samples cannot distinguish navigation, body collision and terrain.

All-round Director samples with at least one accepted horde or overrun order appeared in 12 of 12 rooms. These include redirects. An order does not establish that a horde reached a particular player.

## What the CPUs were doing

One observation per standing CPU per second, using its last order up to 1.25 seconds old. This avoids overcounting bots that change their minds frequently. Each observation has equal weight, so larger rooms and longer-lived bots contribute more. Only selected actions are shown.

| Phase | Samples | Flee horde | Regroup | Approach exit | Board |
| --- | ---: | ---: | ---: | ---: | ---: |
| Gather | 74,799 | 22.0% | 11.1% | 0.0% | 0.0% |
| Make the run | 67,486 | 23.0% | 14.0% | 0.0% | 0.0% |
| Defending · outside | 26,572 | 41.4% | 3.2% | 34.4% | 0.0% |
| Defending · inside | 1,300 | 13.4% | 0.0% | 0.6% | 0.0% |
| Boarding open | 2,466 | 0.1% | 0.0% | 0.3% | 98.8% |

Outside the defense ring before boarding, the latest order reports the following numbers of visible infected within 25 units. These include special infected. A retreat order can persist after a CPU has escaped the immediate threat.

| Nearby infected | Samples | Flee horde | Regroup | Approach exit | Board |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 13,988 | 16.6% | 1.9% | 65.4% | 0.0% |
| 1–2 | 8,758 | 56.2% | 6.3% | 0.0% | 0.0% |
| 3–5 | 2,824 | 97.5% | 0.5% | 0.0% | 0.0% |
| 6+ | 1,002 | 99.8% | 0.2% | 0.0% | 0.0% |

For bots outside before boarding, compare distance to the exit one second later. Both samples must show the same CPU standing. The middle band allows a one-unit change. A bot may change orders or take a useful detour during the interval.

| Starting order | Seconds | Closer | Within ±1 | Farther | Mean gain (units) |
| --- | ---: | ---: | ---: | ---: | ---: |
| escape horde | 10,902 | 26.2% | 11.2% | 62.6% | -4.22 |
| regroup | 837 | 31.5% | 19.6% | 48.9% | -1.38 |
| approach exit | 9,116 | 84.1% | 7.6% | 8.3% | +8.63 |
| engage | 1,683 | 54.5% | 7.8% | 37.7% | +3.06 |
| avoid | 1,207 | 45.7% | 10.5% | 43.8% | +1.51 |


## One decision at a time

122,240 observations include 102,400 fully crossed cases and 19,840 controls. The table counts horde retreats by eight healthy, lone rifle users across both modes and four profiles. Each starts in an open lane with the closest pursuer 16 units ahead when present. The final column uses separate cases with a downed ally five units away, 84 units from the exit, across all eight clocks.

| Walkers placed | 05:00 at 100 | 05:00 at 25 | 01:00 at 100 | 00:30 at 100 | Aid attempts / 64 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 0 | 0 | 0 | 0 | 64 |
| 1 | 0 | 0 | 0 | 0 | 0 |
| 2 | 4 | 0 | 4 | 0 | 0 |
| 3 | 8 | 0 | 8 | 0 | 0 |
| 5 | 8 | 8 | 8 | 0 | 0 |
| 10 | 8 | 8 | 8 | 0 | 0 |
| 15 | 8 | 8 | 8 | 0 | 0 |
| 25 | 8 | 8 | 8 | 0 | 0 |
| 50 | 8 | 8 | 8 | 0 | 0 |
| 100 | 8 | 8 | 8 | 0 | 0 |

With a clear lane and one standing partner, the following counts show how often the CPU chose “wait for squad” out of eight decisions per cell. Distances are in map units.

| Partner distance | 14:00 | 11:00 | 09:00 | 07:00 | 05:00 | 03:00 | 01:00 | 00:30 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 5 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| 25 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| 50 | 8 | 8 | 8 | 8 | 0 | 0 | 0 | 0 |
| 100 | 8 | 8 | 8 | 8 | 0 | 0 | 0 | 0 |
| 250 | 8 | 8 | 8 | 8 | 0 | 0 | 0 | 0 |

In 3,840 matched loadout cases per condition, bots fired at the rival 216 times without a prior incident and 2,160 times after a recent hostile hit. These counts include empty guns and cases where the CPU had to prioritize Walkers.

## Moving encounters

11,520 flat-floor trials begin 84 units from the exit. Each Walker count has the same mix of profiles, modes, partners, approach directions, seeds and defense conditions. Times are per focal CPU. A retreat second is one second spent in “escape horde”. A grid flag means either survivor left the modeled graph.

**Use the 15-second column to compare approaches.** Even a partner starting 50 units away can cover at most 240 more units in that window, inside the 300-unit graph. Full trials last up to 90 seconds. Their later results include out-of-grid movement and are sensitive to graph size.

| Walkers placed | Trials | Ring by 15s | Ever in ring | Boarded | Mean retreat (s) | Grid flags |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1152 | 100.0% | 100.0% | 100.0% | 0.0 | 0 |
| 1 | 1152 | 100.0% | 100.0% | 100.0% | 0.0 | 0 |
| 2 | 1152 | 81.9% | 97.6% | 95.8% | 2.5 | 33 |
| 3 | 1152 | 67.2% | 95.1% | 87.2% | 6.4 | 54 |
| 5 | 1152 | 55.9% | 83.4% | 63.3% | 11.0 | 288 |
| 10 | 1152 | 55.6% | 64.5% | 49.3% | 19.7 | 515 |
| 15 | 1152 | 55.9% | 76.6% | 50.1% | 19.1 | 374 |
| 25 | 1152 | 55.6% | 59.5% | 43.8% | 23.6 | 556 |
| 50 | 1152 | 55.6% | 58.1% | 43.5% | 24.3 | 575 |
| 100 | 1152 | 55.6% | 58.7% | 43.1% | 24.5 | 577 |

The next comparison fixes the start at 05:00 with five or more Walkers and a fresh 60-second hold. A near partner starts five units to the side. A far partner starts 50 units away.

| Partner | Trials | Ring by 15s | Ever in ring | Boarded | Mean retreat (s) | Grid flags |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| alone | 576 | 33.3% | 52.1% | 18.1% | 36.2 | 392 |
| near | 576 | 33.7% | 62.7% | 20.5% | 34.4 | 324 |
| far | 576 | 33.7% | 63.2% | 24.5% | 32.2 | 384 |
| down | 576 | 33.3% | 47.6% | 17.7% | 36.6 | 386 |

The same 2,304 trials grouped by pack direction show how a retreat can take a CPU straight toward the exit when the pack is behind it.

| Walker approach | Trials | Ring by 15s | Ever in ring | Boarded | Mean retreat (s) | Grid flags |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| back | 768 | 100.0% | 100.0% | 46.4% | 14.3 | 166 |
| front | 768 | 0.3% | 28.4% | 2.0% | 48.5 | 709 |
| surround | 768 | 0.3% | 40.8% | 12.2% | 41.9 | 611 |

Starting clock and defense credit vary together. Each row includes all Walker counts and support states.

| Start and defense left | Trials | Ring by 15s | Ever in ring | Boarded | Mean retreat (s) | Grid flags |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 05:00 · 60s | 3840 | 52.5% | 73.0% | 49.1% | 22.3 | 1533 |
| 01:00 · 20s | 3840 | 52.5% | 64.9% | 53.8% | 17.0 | 1439 |
| 00:30 · open | 3840 | 100.0% | 100.0% | 100.0% | 0.0 | 0 |

The focal bot took 0 hits from 30,305 windups. Open ground, instantaneous turns and no body blocking make dodging unusually easy here. Use the room traces for damage and survival.
