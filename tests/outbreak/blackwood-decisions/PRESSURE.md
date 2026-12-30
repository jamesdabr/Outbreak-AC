# Blackwood CPU pressure results

See [method and reproduction](README.md#pressure-study) for the setup and limitations. Only the full rooms use Blackwood physics, the live Director and the full roster of CPU opponents.

Across 12 matches, 244 of 260 eligible bots came within 80 units, 236 entered the ring and 75 escaped. Boarding opened in 12 matches.

## Blackwood rooms

Each row is a full headless match. Both human slots disconnect after the first tick. Squads has 14 CPUs with two missing from the first squad. Rogues has 30 CPUs. Each seed starts with empty rotation history. Small samples and different rosters limit comparisons.

| Room | Site | Live at 05:00 | Within 80 | Inside by 04:00 | Inside 32 ever | Best hold (s) | End hold (s) | Escaped / seats | Stalled |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Squads 11 | Rail Yard | 14 | 9 | 7 | 8 | 60.0 | 60.0 | 2 / 7 | 0 |
| Squads 12 | Highway Gate | 14 | 12 | 12 | 12 | 60.0 | 60.0 | 0 / 7 | 0 |
| Squads 13 | Rail Yard | 14 | 13 | 13 | 13 | 60.0 | 60.0 | 2 / 7 | 0 |
| Squads 14 | Helipad | 10 | 10 | 10 | 10 | 60.0 | 60.0 | 2 / 6 | 0 |
| Squads 15 | Rail Yard | 14 | 10 | 10 | 10 | 60.0 | 60.0 | 3 / 7 | 0 |
| Squads 16 | Highway Gate | 14 | 14 | 12 | 13 | 60.0 | 60.0 | 4 / 7 | 0 |
| Rogues 11 | Helipad | 30 | 29 | 27 | 28 | 60.0 | 60.0 | 14 / 15 | 0 |
| Rogues 12 | Highway Gate | 30 | 30 | 26 | 27 | 60.0 | 60.0 | 10 / 15 | 0 |
| Rogues 13 | Highway Gate | 30 | 30 | 29 | 30 | 60.0 | 60.0 | 13 / 15 | 0 |
| Rogues 14 | Rail Yard | 30 | 28 | 27 | 27 | 60.0 | 60.0 | 9 / 15 | 0 |
| Rogues 15 | Rail Yard | 30 | 30 | 30 | 30 | 60.0 | 60.0 | 6 / 15 | 0 |
| Rogues 16 | Rail Yard | 30 | 29 | 27 | 28 | 60.0 | 60.0 | 10 / 15 | 0 |

- Squads reached the ring with 66 of 80 eligible bots. Boarding opened in 6 of six rooms. 13 escaped. Infected caused 11 of 63 down events in the last phase.
- Rogues reached the ring with 170 of 180 eligible bots. Boarding opened in 6 of six rooms. 62 escaped. Infected caused 7 of 118 down events in the last phase.

Live includes downed survivors at the cutoff. Approach counts any standing one-second sample within 80 units or a confirmed entry. Ring entries count distinct CPUs in the engine’s presence events during the first minute of defense and across the whole extraction phase. Best hold uses those events and one-second snapshots. An empty ring pauses credit and starts losing it after ten seconds. Boarding requires a 60-second hold, then a four-unit horizontal radius and two-unit height tolerance.

A stall requires standing with movement input at all 61 samples of the final minute, never more than 0.25 map units from the last position, and at least 40 CPU reports, all “board”. This identifies a symptom. Position samples cannot distinguish navigation, body collision and terrain.

All-round Director samples with at least one accepted horde or overrun order appeared in 12 of 12 rooms. These include redirects. An order does not establish that a horde reached a particular player.

## CPU firefights

A pair counts once per match and phase when one CPU aims a firearm at the other. Near a site counts pairs within 40 units of the same hub, terminal or exit at the one-second sample preceding their first attempt. This measures location even when a site is inactive. Both ways means each aimed at the other at least once that phase. Return fire counts attempts against the most recent attacker within four seconds of taking damage. Attempts are recorded before accuracy and obstruction checks. Each row combines six rooms.

| Mode and phase | Pairs | Near a site | Both ways | Attempts | Return fire |
| --- | ---: | ---: | ---: | ---: | ---: |
| Squads · Gather | 10 | 7 | 8 | 72 | 27 |
| Squads · Make the Run | 152 | 17 | 107 | 1507 | 651 |
| Squads · Extraction | 130 | 73 | 76 | 650 | 189 |
| Rogues · Gather | 71 | 61 | 56 | 1340 | 711 |
| Rogues · Make the Run | 576 | 192 | 439 | 6708 | 3394 |
| Rogues · Extraction | 208 | 155 | 116 | 927 | 442 |


## What the CPUs were doing

One observation per standing CPU per second, using its last order up to 1.25 seconds old. This avoids overcounting bots that change their minds frequently. Each observation has equal weight, so larger rooms and longer-lived bots contribute more. Only selected actions are shown.

| Phase | Samples | Flee horde | Regroup | Approach exit | Board |
| --- | ---: | ---: | ---: | ---: | ---: |
| Gather | 78,097 | 14.3% | 12.5% | 0.0% | 0.0% |
| Make the run | 68,038 | 15.0% | 14.7% | 0.0% | 0.0% |
| Defending · outside | 5,756 | 3.0% | 0.3% | 57.5% | 0.0% |
| Defending · inside | 3,580 | 1.9% | 0.0% | 0.2% | 0.0% |
| Boarding open | 276 | 0.0% | 0.0% | 0.7% | 83.3% |

Outside the defense ring before boarding, the latest order reports the following numbers of visible infected within 25 units. These include special infected. A retreat order can persist after a CPU has escaped the immediate threat.

| Nearby infected | Samples | Flee horde | Regroup | Approach exit | Board |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 | 3,814 | 0.2% | 0.3% | 86.8% | 0.0% |
| 1–2 | 1,001 | 2.4% | 0.1% | 0.0% | 0.0% |
| 3–5 | 557 | 10.8% | 0.4% | 0.0% | 0.0% |
| 6+ | 384 | 21.6% | 0.0% | 0.0% | 0.0% |

For bots outside before boarding, compare distance to the exit one second later. Both samples must show the same CPU standing. The middle band allows a one-unit change. A bot may change orders or take a useful detour during the interval.

| Starting order | Seconds | Closer | Within ±1 | Farther | Mean gain (units) |
| --- | ---: | ---: | ---: | ---: | ---: |
| All orders | 5,721 | 89.8% | 2.9% | 7.3% | +10.23 |
| escape horde | 173 | 51.4% | 7.5% | 41.0% | +1.86 |
| regroup | 15 | 93.3% | 0.0% | 6.7% | +10.07 |
| approach exit | 3,305 | 98.2% | 0.9% | 1.0% | +12.08 |
| engage | 1,076 | 80.2% | 5.1% | 14.7% | +8.38 |
| flank | 340 | 66.8% | 8.8% | 24.4% | +5.62 |
| avoid | 480 | 88.1% | 4.0% | 7.9% | +9.29 |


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

In 3,840 matched loadout cases per condition, bots fired at the rival 72 times without a prior incident and 2,160 times after a recent hostile hit. These counts include empty guns and cases where the CPU had to prioritize Walkers.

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
