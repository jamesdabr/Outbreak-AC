# Blackwood CPU pressure results

See [method and reproduction](README.md#pressure-study) for the setup and limitations. Only the full rooms use Blackwood physics, the live Director and the full roster of CPU opponents.

Across 12 matches, 229 of 260 eligible bots came within 80 units, 204 entered the ring and 41 escaped. Boarding opened in 12 matches.

## Blackwood rooms

Each row is a full headless match. Both human slots disconnect after the first tick. Squads has 14 CPUs with two missing from the first squad. Rogues has 30 CPUs. Each seed starts with empty rotation history. Small samples and different rosters limit comparisons.

| Room | Site | Live at 05:00 | Within 80 | Inside by 04:00 | Inside 32 ever | Best hold (s) | End hold (s) | Escaped / seats | Stalled |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Squads 11 | Rail Yard | 14 | 13 | 12 | 12 | 60.0 | 60.0 | 2 / 7 | 0 |
| Squads 12 | Highway Gate | 14 | 12 | 11 | 12 | 60.0 | 60.0 | 2 / 7 | 0 |
| Squads 13 | Rail Yard | 12 | 11 | 9 | 11 | 60.0 | 60.0 | 4 / 8 | 0 |
| Squads 14 | Helipad | 14 | 11 | 9 | 10 | 60.0 | 60.0 | 2 / 7 | 0 |
| Squads 15 | Rail Yard | 14 | 14 | 12 | 12 | 60.0 | 60.0 | 2 / 7 | 0 |
| Squads 16 | Highway Gate | 12 | 12 | 11 | 11 | 60.0 | 60.0 | 2 / 8 | 0 |
| Rogues 11 | Helipad | 30 | 28 | 23 | 25 | 60.0 | 60.0 | 7 / 15 | 0 |
| Rogues 12 | Highway Gate | 30 | 28 | 26 | 26 | 60.0 | 60.0 | 3 / 15 | 0 |
| Rogues 13 | Highway Gate | 30 | 28 | 24 | 25 | 60.0 | 60.0 | 3 / 15 | 0 |
| Rogues 14 | Rail Yard | 30 | 27 | 22 | 23 | 60.0 | 60.0 | 5 / 15 | 0 |
| Rogues 15 | Rail Yard | 30 | 24 | 18 | 19 | 60.0 | 60.0 | 5 / 15 | 0 |
| Rogues 16 | Rail Yard | 30 | 21 | 18 | 18 | 60.0 | 60.0 | 4 / 15 | 0 |

- Squads reached the ring with 68 of 80 eligible bots. Boarding opened in 6 of six rooms. 14 escaped. Infected caused 10 of 64 down events in the last phase.
- Rogues reached the ring with 136 of 180 eligible bots. Boarding opened in 6 of six rooms. 27 escaped. Infected caused 13 of 151 down events in the last phase.

Live includes downed survivors at the cutoff. Approach counts any standing one-second sample within 80 units or a confirmed entry. Ring entries count distinct CPUs in the engine’s presence events during the first minute of defense and across the whole extraction phase. Best hold uses those events and one-second snapshots. An empty ring pauses credit and starts losing it after ten seconds. Boarding requires a 60-second hold, then a four-unit horizontal radius and two-unit height tolerance.

A stall requires standing with movement input at all 61 samples of the final minute, never more than 0.25 map units from the last position, and at least 40 CPU reports, all “board”. This identifies a symptom. Position samples cannot distinguish navigation, body collision and terrain.

All-round Director samples with at least one accepted horde or overrun order appeared in 12 of 12 rooms. These include redirects. An order does not establish that a horde reached a particular player.

## What the CPUs were doing

One observation per standing CPU per second, using its last order up to 1.25 seconds old. This avoids overcounting bots that change their minds frequently. Each observation has equal weight, so larger rooms and longer-lived bots contribute more. Only selected actions are shown.

| Phase | Samples | Flee horde | Regroup | Approach exit | Board |
| --- | ---: | ---: | ---: | ---: | ---: |
| Gather | 75,332 | 15.0% | 12.7% | 0.0% | 0.0% |
| Make the run | 67,743 | 16.4% | 14.6% | 0.0% | 0.0% |
| Defending · outside | 6,305 | 3.6% | 0.3% | 49.2% | 0.0% |
| Defending · inside | 2,576 | 3.0% | 0.0% | 0.3% | 0.0% |
| Boarding open | 257 | 0.0% | 0.0% | 0.0% | 94.6% |

Outside the defense ring before boarding, the latest order reports the following numbers of visible infected within 25 units. These include special infected. A retreat order can persist after a CPU has escaped the immediate threat.

| Nearby infected | Samples | Flee horde | Regroup | Approach exit | Board |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 3,772 | 0.2% | 0.3% | 82.3% | 0.0% |
| 1–2 | 1,289 | 4.1% | 0.4% | 0.0% | 0.0% |
| 3–5 | 779 | 11.0% | 0.0% | 0.0% | 0.0% |
| 6+ | 465 | 18.1% | 0.0% | 0.0% | 0.0% |

For bots outside before boarding, compare distance to the exit one second later. Both samples must show the same CPU standing. The middle band allows a one-unit change. A bot may change orders or take a useful detour during the interval.

| Starting order | Seconds | Closer | Within ±1 | Farther | Mean gain (units) |
| --- | ---: | ---: | ---: | ---: | ---: |
| All orders | 6,241 | 88.6% | 3.1% | 8.3% | +9.75 |
| escape horde | 223 | 56.1% | 8.1% | 35.9% | +1.88 |
| regroup | 18 | 88.9% | 11.1% | 0.0% | +8.72 |
| approach exit | 3,098 | 98.5% | 0.8% | 0.7% | +11.84 |
| engage | 1,540 | 81.6% | 4.6% | 13.8% | +8.54 |
| flank | 380 | 67.4% | 8.4% | 24.2% | +5.69 |
| avoid | 598 | 88.8% | 4.2% | 7.0% | +9.49 |


## One decision at a time

122,240 observations include 102,400 fully crossed cases and 19,840 controls. The table counts horde retreats by eight healthy, lone rifle users across both modes and four profiles. Each starts in an open lane with the closest pursuer 16 units ahead when present. The final column uses separate cases with a downed ally five units away, 84 units from the exit, across all eight clocks.

| Walkers placed | 05:00 at 100 | 05:00 at 25 | 01:00 at 100 | 00:30 at 100 | Aid attempts / 64 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 0 | 0 | 0 | 0 | 64 |
| 1 | 0 | 0 | 0 | 0 | 0 |
| 2 | 0 | 0 | 0 | 0 | 0 |
| 3 | 0 | 0 | 0 | 0 | 0 |
| 5 | 0 | 0 | 0 | 0 | 0 |
| 10 | 0 | 0 | 0 | 0 | 0 |
| 15 | 0 | 0 | 0 | 0 | 0 |
| 25 | 0 | 0 | 0 | 0 | 0 |
| 50 | 0 | 0 | 0 | 0 | 0 |
| 100 | 0 | 0 | 0 | 0 | 0 |

With a clear lane and one standing partner, the following counts show how often the CPU chose “wait for squad” out of eight decisions per cell. Distances are in map units.

| Partner distance | 14:00 | 11:00 | 09:00 | 07:00 | 05:00 | 03:00 | 01:00 | 00:30 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 5 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| 25 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| 50 | 8 | 8 | 8 | 8 | 0 | 0 | 0 | 0 |
| 100 | 8 | 8 | 8 | 8 | 0 | 0 | 0 | 0 |
| 250 | 8 | 8 | 8 | 8 | 0 | 0 | 0 | 0 |

In 3,840 matched loadout cases per condition, bots fired at the rival 298 times without a prior incident and 2,160 times after a recent hostile hit. These counts include empty guns and cases where the CPU had to prioritize Walkers.

## Moving encounters

11,520 flat-floor trials begin 84 units from the exit. Each Walker count has the same mix of profiles, modes, partners, approach directions, seeds and defense conditions. Times are per focal CPU. A retreat second is one second spent in “escape horde”. A grid flag means either survivor left the modeled graph.

**Use the 15-second column to compare approaches.** Even a partner starting 50 units away can cover at most 240 more units in that window, inside the 300-unit graph. Full trials last up to 90 seconds. Their later results include out-of-grid movement and are sensitive to graph size.

| Walkers placed | Trials | Ring by 15s | Ever in ring | Boarded | Mean retreat (s) | Grid flags |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 1152 | 100.0% | 100.0% | 100.0% | 0.0 | 0 |
| 1 | 1152 | 100.0% | 100.0% | 100.0% | 0.0 | 0 |
| 2 | 1152 | 99.3% | 100.0% | 100.0% | 0.0 | 0 |
| 3 | 1152 | 98.6% | 100.0% | 100.0% | 0.0 | 0 |
| 5 | 1152 | 95.6% | 100.0% | 100.0% | 0.1 | 0 |
| 10 | 1152 | 89.1% | 100.0% | 99.3% | 0.4 | 0 |
| 15 | 1152 | 93.3% | 100.0% | 100.0% | 0.4 | 0 |
| 25 | 1152 | 89.8% | 99.9% | 98.7% | 0.4 | 1 |
| 50 | 1152 | 80.5% | 100.0% | 94.2% | 0.7 | 9 |
| 100 | 1152 | 85.9% | 100.0% | 93.5% | 0.7 | 6 |

The next comparison fixes the start at 05:00 with five or more Walkers and a fresh 60-second hold. A near partner starts five units to the side. A far partner starts 50 units away.

| Partner | Trials | Ring by 15s | Ever in ring | Boarded | Mean retreat (s) | Grid flags |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| alone | 576 | 61.8% | 100.0% | 87.5% | 1.4 | 8 |
| near | 576 | 71.5% | 100.0% | 96.4% | 1.3 | 6 |
| far | 576 | 72.2% | 100.0% | 98.4% | 1.2 | 2 |
| down | 576 | 63.2% | 100.0% | 89.6% | 1.3 | 0 |

The same 2,304 trials grouped by pack direction show how a retreat can take a CPU straight toward the exit when the pack is behind it.

| Walker approach | Trials | Ring by 15s | Ever in ring | Boarded | Mean retreat (s) | Grid flags |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| back | 768 | 100.0% | 100.0% | 100.0% | 0.0 | 0 |
| front | 768 | 45.8% | 100.0% | 87.6% | 1.4 | 14 |
| surround | 768 | 55.7% | 100.0% | 91.3% | 2.6 | 2 |

Starting clock and defense credit vary together. Each row includes all Walker counts and support states.

| Start and defense left | Trials | Ring by 15s | Ever in ring | Boarded | Mean retreat (s) | Grid flags |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 05:00 · 60s | 3840 | 79.9% | 100.0% | 95.8% | 0.8 | 16 |
| 01:00 · 20s | 3840 | 99.7% | 100.0% | 99.9% | 0.0 | 0 |
| 00:30 · open | 3840 | 100.0% | 100.0% | 100.0% | 0.0 | 0 |

The focal bot took 331 hits from 63,359 windups. Open ground, instantaneous turns and no body blocking make dodging unusually easy here. Use the room traces for damage and survival.
