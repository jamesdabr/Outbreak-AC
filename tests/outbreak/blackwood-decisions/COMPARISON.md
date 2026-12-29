# Blackwood CPU retreats and extraction

We ran the post-collision build `b75dba70` and the revised CPU behavior on the same 12 Blackwood rooms. Each run used seeds 11–16 in Squads and Rogues. The exit site matched within each pair. The Director, infected, seat rules, 60-second defense and boarding radius stayed the same. CPU actions can change later events, including how many survivors reach 05:00 and how many seats are offered.

**More CPUs reached the fight, and it happened earlier.** Eleven of twelve rooms had more ring entries. Squads escapes rose from 7 to 14 and Rogues escapes rose from 8 to 27. Two rooms had fewer escapes, both at Highway Gate. In Rogues 12, for instance, 26 CPUs reached the ring, but only 3 escaped.

**Watch the clock in the next human playtest.** Boarding opened with 03:45–04:00 remaining in all twelve revised rooms, and only 41 of 134 seats were used. The later urgency stages are covered by controlled tests. These full matches mostly show the impact of the initial approach and defense. Check whether a human stopping for gear can still reach a contested exit.

## Full matches

| Measure | After collision fix | With revised CPUs |
| --- | ---: | ---: |
| Came within 80 units | 200/256 (78.1%) | 229/260 (88.1%) |
| Entered within the first minute of defense | 69/256 (27.0%) | 195/260 (75.0%) |
| Entered the ring at any time | 136/256 (53.1%) | 204/260 (78.5%) |
| Extracted | 15/256 (5.9%) | 41/260 (15.8%) |
| Rooms where boarding opened | 3/12 | 12/12 |
| Rooms with at least one escape | 2/12 | 12/12 |
| Available seats across rooms | 133 | 134 |
| Final-phase downs caused by infected | 7/180 | 23/215 |
| Stationary boarding stalls in the final minute | 0 | 0 |

Ratios for approach, entry and escape use the CPUs still eligible at 05:00. Each CPU counts once per measure. A room with no successful escape ends in a loss for everyone, even if boarding opened.

## Progress outside the ring

Observations cover standing CPUs outside the defense ring before boarding opened. Movement compares each CPU with its own position one second later when still standing. The gain includes every order, so a change in the name of an action cannot improve it.

| Measure | After collision fix | With revised CPUs |
| --- | ---: | ---: |
| Seconds sampled | 30,093 | 6,305 |
| Horde retreat order | 42.0% | 3.6% |
| With 1–2 nearby infected | 56.2% | 4.1% |
| With 3–5 nearby infected | 94.4% | 11.0% |
| With 6+ nearby infected | 99.8% | 18.1% |
| Moving closer by more than one unit | 51.0% | 88.6% |
| Mean gain in map units per second | +1.30 | +9.75 |

## By room

Each cell shows the collision fix followed by the revised CPUs. Hold is the most defense time earned in seconds.

| Room | Exit | Eligible | Entered ring | Best hold | Escaped |
| --- | --- | ---: | ---: | ---: | ---: |
| Squads 11 | Rail Yard | 12 → 14 | 5 → 12 | 22.9 → 60.0 | 0 → 2 |
| Squads 12 | Highway Gate | 14 → 14 | 8 → 12 | 60.0 → 60.0 | 0 → 2 |
| Squads 13 | Rail Yard | 14 → 12 | 7 → 11 | 41.4 → 60.0 | 0 → 4 |
| Squads 14 | Helipad | 12 → 14 | 4 → 10 | 7.75 → 60.0 | 0 → 2 |
| Squads 15 | Rail Yard | 10 → 14 | 5 → 12 | 57.7 → 60.0 | 0 → 2 |
| Squads 16 | Highway Gate | 14 → 12 | 12 → 11 | 60.0 → 60.0 | 7 → 2 |
| Rogues 11 | Helipad | 30 → 30 | 18 → 25 | 53.25 → 60.0 | 0 → 7 |
| Rogues 12 | Highway Gate | 30 → 30 | 23 → 26 | 60.0 → 60.0 | 8 → 3 |
| Rogues 13 | Highway Gate | 30 → 30 | 18 → 25 | 41.25 → 60.0 | 0 → 3 |
| Rogues 14 | Rail Yard | 30 → 30 | 11 → 23 | 29.25 → 60.0 | 0 → 5 |
| Rogues 15 | Rail Yard | 30 → 30 | 11 → 19 | 29.35 → 60.0 | 0 → 5 |
| Rogues 16 | Rail Yard | 30 → 30 | 14 → 18 | 42.15 → 60.0 | 0 → 4 |

## Controlled approaches

Each CPU started 84 units from extraction. The first 15 seconds stay inside the modeled grid. The pack-direction rows start at 05:00 with five or more Walkers, a fresh hold and equal coverage across both modes, all four profiles and four support conditions.

| Reached the ring within 15 seconds | Trials per build | After collision fix | With revised CPUs |
| --- | ---: | ---: | ---: |
| All starts | 11,520 | 68.3% | 93.2% |
| Pack ahead | 768 | 0.3% | 45.8% |
| Surrounded | 768 | 0.3% | 55.7% |
| Pack behind | 768 | 100.0% | 100.0% |

The flat-floor model makes dodging easier and omits PvP, props and new spawns. The full matches include those systems and run without human players. Six rooms per mode are enough to spot failure cases and too few to predict human win rates.

## Other checks

- Across the standard short encounters, combat success rose from 62.8% to 72.9%. Escaping a horde with no damage and a gap of at least 25 units fell from 90.6% to 87.8%. Boarding stayed at 98.1%. The scenarios and success criteria stayed fixed.
- In a separate local engine check, a single CPU started in four positions on the raised bank near Highway Gate from the previous Rogues 12 trace. Boarding was open and the other survivors were removed. The original CPU stayed pinned for 45 seconds in each run. The revised CPU took a terrain detour and boarded in 12.65–12.75 seconds. This restaging isolates movement and does not replay the full encounter.
- To repeat the comparison, run the [pressure study](README.md#pressure-study) in separate directories on both revisions. Use the current [study.py](study.py) on both sets of traces to include the first-minute and all-orders rows. Compare the same mode and seed in each `rooms.csv`. See the [current results](PRESSURE.md) for the full tables.
