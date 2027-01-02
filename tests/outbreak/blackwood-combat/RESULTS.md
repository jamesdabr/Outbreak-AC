# Blackwood combat and pursuit results

**Keep ordinary Walker movement and test the revised combat in human squads before changing special damage.** The new behavior removes three repeatable information and aiming errors. The main cost is fewer survivors reaching boarding in staged fights with both special types present. Full matches still have sparse rescues, widely separated squads and many empty exits.

Five investigations used the [existing embedded game and Director](README.md) with the preceding [gameplay changes](../blackwood-gameplay/RESULTS.md) in the starting build. All comparisons below use matched starting cases. Each proposed fix had a separate trial before the combined rerun. No population, damage, weapon accuracy roll, health, extraction, scoring or revive settings changed. Counts describe these trials. Small groups, repeated seeds and evolving random streams limit generalization.

## What changed and why

1. **Correct the shared shooting error first.** Both an unopposed rifle and a PvP shotgun changed effectiveness when the street rotated. The [CPU miss endpoint](../../../source/src/outbreaksolo.h) moved by ±2 along world X. In one orientation a nominal miss could travel straight through a target. The horizontal displacement now rotates with the shot using 12 possible directions, retaining the two-unit radius, one-unit lift and one random draw. A purely sideways alternative removed the same bias but reduced kills to 129 from 147, reduced head hits to 27 from 60 and added 22 friendly HP lost. The rotating alternative alone recorded 148 kills, 41 head hits and no friendly damage. Guards check the same possible trajectories across an active helper, retaining the exception for that helper’s sole attacker.
2. **Make ambushes possible.** A line-of-sight check alone let CPUs immediately aim backward. Outside eight units, the rear 120° now needs a recent direct hit or a rival within eight units of a heard gunshot position. Both cues expire after four seconds. Sight is still required. These angle and distance choices are provisional. The rule applies on each scan and can lose a previously seen rival after a turn. A shot can alert the CPU to another visible rival near its source.
3. **Keep Stalker isolation judgments within perception.** A squadmate inside 24 units of a candidate added a 14-unit priority penalty even through a wall or past the Stalker’s range. The [target ranking](../../../source/src/soloinfected.h) now checks that the helper is visible and in range. The Walker scan, hearing, routes and memory stay unchanged.
4. **Check downstream costs.** Rerun controlled duels, pursuit, rescues, openings and contested defenses, then complete rooms. Check additional seeds wherever the result could change a balance decision. The timing runs alternate builds with only one room running at a time.

## CPU effectiveness

| [21 infected scenarios](engage.md), eight seeds each | Before | After |
|---|---:|---:|
| First accepted round, median when firing | 250 ms | 250 ms |
| Hits / firearm rounds | 568/720 (78.9%) | 547/716 (76.4%) |
| Head hits / fatal headshots | 60 / 27 | 41 / 18 |
| Kills / rounds per kill | 147 / 4.90 | 149 / 4.81 |
| HP dealt / lost to infected | 11,860 / 1,466 | 11,096 / 1,402 |
| Non-nearest target / shots with a choice | 58/282 | 63/292 |
| Fallback shots / successful breaks among 160 retreating CPUs | 139 / 108 | 162 / 120 |
| Deaths / CPU lives | 12/216 | 8/216 |
| Deaths surrounded by 10 / 20, eight lives each | 4 / 8 | 2 / 6 |
| Compass seeds where turning changed hit outcome | 8/32 | 0/32 |

In the four compass directions east, west, south and north the opening hits went from 30, 26, 24 and 24 to 27 each per 32 identical starts. The isolated shooter aimed at the Stalker on 36/37 mixed shots before and 29/29 after. CPUs do prioritize threats. All 24 new frontal encounters with 5, 10 or 20 Walkers triggered retreats without injury. Only a subset needed to fire. A four-CPU squad against 20 Walkers or 10 plus a Stalker scored 45 kills on 242 rounds after the changes, with no deaths. Peak pair gaps still approached 100 units. All four observed last-round reloads lasted 2.5 seconds. With a spare pistol, all four eligible CPUs switched. The three-round, no-reserve case produced only two shots across eight encounters on the new build. Rounds per kill is a group measure and includes any melee kills.

| [Mirrored PvP](pvp.md), 288 rooms plus 128 first shells per build | Before | After |
|---|---:|---:|
| Silent rear shot when first to decide | 8/8 | 0/8 |
| Reply within 100 ms when already fired upon | 8/8 | 8/8 |
| Fired by 150 ms, door / wall, 16 trials each | 16 / 0 | 16 / 0 |
| First shotgun shell, HP east–west / north–south | 47.58 / 32.34 | 41.59 / 41.72 |
| Rifle wins / pistol wins / unresolved | 8 / 5 / 19 | 7 / 4 / 21 |
| West wins / east wins in those duels | 5 / 8 | 3 / 8 |
| Truck, CPUs losing sight / taking cover or withdrawing, of 64 | 56 / 58 | 56 / 58 |
| 4v4 switches / shared target shots within 500 ms | 751 / 783 | 740 / 841 |
| 2v2 median first PvP shot, clear / six Walkers | 0.05 / 3.275 s | 0.05 / 3.775 s |
| 2v2 rooms with a down, clear / six Walkers, of 16 | 13 / 3 | 11 / 6 |
| Rooms firing / with a down / with a death | 259 / 168 / 128 | 258 / 166 / 129 |

The separate rear-only build kept 110 of 176 rooms with a down and changed rooms with deaths from 70 to 71. On the combined build the formerly silent defenders returned fire 50–150 ms after the aggressor fired. Both versions still fired immediately in all 16 hostile 44-unit duels. At that range without hostility, eight fired later and none immediately. Cautious neutral pairs stayed peaceful. A 15-second cutoff leaves most unequal duels unresolved. Cover breaks can result from either player moving. Shared targets and lateral movement alone cannot establish planned coordination or flanking.

## Infected perception and escape

The [30 pursuit cases](track.md) used eight inputs each. With a hidden ally and with an ally beyond range, the Stalker chose the nearer survivor in 0/8 → 8/8 trials each. It still chose the other survivor in all eight visible-helper trials. **All other 224 records matched exactly**, including steering samples. A normal Walker perceived the front and rear equally at 20 units, acquired at 47 and did not acquire at 50 in the short observation. Sound behind a wall prompted investigation without a lock. Fleeing escaped injury in all eight trials. Four approaching Walkers reached all four sectors within 12 units in every pack trial, with a median four hits from the pack.

![Two recorded Walker and survivor paths near the school](pursuit.svg)

At the bus, four of eight ever acquired, one attempted a strike and none hit within 12 seconds. A long detour can exhaust a sound memory. At the school corner all eight reacquired and hit, with a median first hit of 6.325 seconds. No engine stall events fired. These cases support keeping the memory limit. The [trace guide](track.md) explains geometric sight, focus, last-known location, route nodes and actual motion.

## Starting Walker speed

The [0% control](running.md) is current production, including ordinary bursts on wounds, alarms and waves. An independent timer allowed selected Walkers to pursue at 8.32 instead of 5.20 units per second for six seconds. It never supplied a target. A stationary survivor 20 units away was hit at 3.75 versus 2.55 seconds. The silent wall and out-of-range controls had identical motion. The change exists only in the test fixture.

| Matched results, before → after | 0% extra | 10% | 15% |
|---|---:|---:|---:|
| Close frontal breaks, eight solo trials | 7 → 8 | 5 → 5 | 5 → 3 |
| Fixed crowds, deaths in 64 lives | 8 → 6 | 8 → 7 | 8 → 7 |
| Fixed crowds, rounds | 218 → 228 | 234 → 257 | 228 → 254 |
| Four-CPU separation over 42 units, seconds of 96 | 22.25 → 16.65 | 16.60 → 27.10 | 6.50 → 19.10 |
| 2v2 crossfire, deaths in 48 lives | 0 → 1 | 2 → 3 | 4 → 4 |
| Live opening, median first infected hit when observed, s | 22.98 → 24.35 | 22.75 → 20.73 | 21.88 → 25.45 |
| Live opening, damage episodes | 41 → 38 | 28 → 40 | 38 → 51 |
| Live opening, HP lost to infected | 4,282 → 4,153 | 3,600 → 4,302 | 3,904 → 5,420 |
| Live opening, rounds | 4,237 → 4,044 | 4,077 → 3,916 | 4,056 → 4,129 |
| Live opening, deaths including returnable lives | 27 → 23 | 23 → 26 | 24 → 31 |
| Live opening, standing at 60 seconds, of 192 | 178 → 177 | 184 → 177 | 184 → 176 |

All six opening groups armed 189/192 slots within 15 seconds and had zero permanent squad wipes. All eight escape-lane pickups succeeded in every treatment. The 12 live rooms per treatment include Director feedback. The fixed crowds hold placement and counts constant. At 15%, damage increased in eight of 12 new openings but the original aggregate moved in the opposite direction. **Keep 0% extra.** Extra speed reliably compresses a straight chase and can close off retreats in crossfire. The trials show no dependable gain in encounter variety or resource pressure.

## Competitive extraction

In the supplied round (Director seed 2917750558), ten survivors at 9:05 became two by 9:10. Six of those eight were originally downed by rivals and two by Walkers. Five deaths came from automatic wipes, two from Walker finishes and one from bleeding out. The Apex dealt 80 HP and caused no downs. CPU 13 extracted alone. The staging uses gear and health samples from the log, with approximate approaches on Checkpoint. It is not a replay of the player’s round.

The [five scenarios](README.md#what-varies) each ran on 12 seeds with all six configurations. Each row has 60 rooms, 528 starting lives and 372 seats per build. The non-Apex Predator rotates between Stalker, Screamer and Brute. An Apex had to be offered and accepted by the live Director and server. Every eligible case passed, including the route and headroom checks. The standard crowd consists of Walkers.

| Configuration | Seats filled before → after | Empty rooms before → after | New contested seconds, mean | New rooms with rival damage | New downs / revives | New rooms with multiple squads extracting |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 206 → 204 | 1 → 2 | 24.3 | 52 | 349 / 25 | 19 |
| Predator | 196 → 212 | 1 → 2 | 24.5 | 52 | 339 / 23 | 19 |
| Apex | 177 → 160 | 6 → 4 | 24.4 | 51 | 388 / 20 | 17 |
| Both | 175 → 148 | 5 → 11 | 23.6 | 49 | 387 / 7 | 16 |
| Both, 10% | 170 → 135 | 7 → 7 | 24.3 | 47 | 401 / 8 | 13 |
| Both, 15% | 163 → 160 | 10 → 6 | 21.7 | 50 | 388 / 20 | 15 |

**Where the losses occurred.** With both specials at ordinary speed, all 528 new-build survivors entered the ring. At boarding, survivors anywhere fell from 203 to 167, standing inside from 182 to 156. The number of deaths before boarding rose from 325 to 361, while deaths after opening went from 16 to 15. Only seven revives completed across 156 assignments. Averages among rooms still defending were 8.7 living or downed at 10 s (60 rooms), 4.6 at 30 s (48) and 3.3 at 60 s (43). These are changing groups. The 20-second last push usually ends earlier.

**Who caused the losses.** On the same new-build arm, rivals caused 237 downs, Walkers 79, Apex 48, Brutes 7, Stalkers 4, Screamers 3 and friendly fire 9. Of 376 deaths, 218 were automatic wipes, 54 bleeds, 47 Walker, 31 Apex, 13 Brute, 9 rival and 4 Stalker finishes. Of 40 rooms losing four or more people in five seconds, 38 had a forced wipe in that first burst. Nine rooms lost two whole squads within five seconds. The [life rules](../../../source/src/sololives.h) resolve a squad’s downed lives together when nobody remains standing. A single finishing event can conceal the earlier crossfire.

**Specials have distinct effects.** Across the same 60 rooms, the Brute accounted for 1,261 HP, the Screamer 512 with 114 redirects, and the Stalker 437. Each species was present in 20 rooms. The Apex delivered 5,463 HP and 623 redirects across 60, versus 5,440 and 410 before. Redirects can count the same Walker repeatedly. The Apex’s nine-unit slam can damage and displace several defenders, then trigger faster pursuit. It attempted an attack in 49 of 60 rooms and was killed in five. Ordinary Predators alone show no consistent penalty to seat use. Apex pressure, rival fire and the limited window for rescue deserve a combined playtest before any damage or spawn changes.

### Checking the decline with both specials

The first six seeds held at 87/186 seats, while the other six fell from 88 to 61. That split prompted a fresh check on seeds 60–83 and two builds with one change each. The fresh 120 rooms also lost seats, 342 → 284 of 744, but empty rooms moved only from 16 to 17. Across these fresh pairs 34 filled more seats, 26 tied and 60 filled fewer. The larger test below combines the original and additional rooms with ordinary gait. The rows share the same 180 starting cases and 1,116 seats.

| Build | Filled | Empty rooms | Rival / Apex / Walker downs | Wipe deaths | Revives | Multi-squad exits |
|---|---:|---:|---:|---:|---:|---:|
| Before | 517 (46.3%) | 21 | 655 / 145 / 241 | 573 | 37 | 61 |
| Rear awareness alone | 516 (46.2%) | 18 | 663 / 151 / 243 | 575 | 37 | 61 |
| Shot scatter alone | 458 (41.0%) | 26 | 697 / 148 / 253 | 637 | 34 | 51 |
| All three changes | 432 (38.7%) | 28 | 722 / 161 / 241 | 635 | 29 | 47 |

The scatter change reproduced much of the decline independently. Later decisions and random draws diverge, so the effects cannot be added. The frequency of four-death bursts was nearly unchanged (119 → 118), even as fewer squads recovered. The direction-independent aim correction removes a reproducible unfair advantage. Its effect on survival is a real playtest risk. I retained the correction and left balance parameters unchanged.

| Approach, 36 rooms each | Occupied seats before → after | New rival / Walker downs | New mean contested time |
|---|---:|---:|---:|
| 12 simultaneous, 8 seats | 107 → 86 of 288 | 297 / 1 | 30.1 s |
| 12 staggered, 8 seats | 162 → 127 of 288 | 170 / 76 | 40.1 s |
| Two squads, 6 seats | 75 → 65 of 216 | 191 / 5 | 20.8 s |
| Late under pressure, 6 seats | 102 → 98 of 216 | 28 / 124 | 14.7 s |
| Four in final defense, 3 seats | 71 → 56 of 108 | 36 / 35 | 9.8 s |

Seed 44 illustrates the range of outcomes. Simultaneous arrival produced 11 rival downs out of 12, ten deaths within five seconds and no winner. The staggered scene yielded seven winners despite twice the Walker count. Across the expanded new sample Red, Blue and Green extracted 62, 245 and 125 survivors. Green appears only in the 12-person cases. Gear, styles and who starts inside also differ. The results show room for distinct outcomes but cannot isolate the effect of tactics or establish faction strength.

## Integrated validation and cost

[Sixteen full generated rooms](../blackwood-gameplay/run.py) per build used identical initial positions, town files and Director seeds. Seat counts depend on the roster at the lock, so totals can diverge in a subset.

| Full-match measure | Before | After |
|---|---:|---:|
| Rooms with PvP damage / damage HP | 6 / 3,104 | 13 / 4,446 |
| Infected kills / friendly HP lost | 10,784 / 668 | 11,229 / 629 |
| First-minute squad wipe | 4/16 | 4/16 |
| Follower time beyond 42 units | 80.1% | 81.6% |
| Rearmed within 15 s of return | 327/672 | 327/692 |
| Rescue assignments / holds / revives | 8 / 2 / 0 | 9 / 5 / 1 |
| Exit entrants / deaths from infected during exit | 92 / 116 | 95 / 128 |
| Rooms extracting / seats filled | 7/16 · 20/118 | 8/16 · 21/118 |
| Twelve validation rooms, seats filled | 11/90 | 14/86 |

The full rooms do not show the same loss of seats. They also have much lower attendance and more pressure outside the exit. Their results are too sparse to establish a match-wide benefit.

In 294 paired rescue cases, the four- and six-Walker guard setups kept 14/14 and 9/14 saves. With just one attacker, friendly damage rose 86 → 164 HP and saves went from 14 to 13, with one unresolved. In 48 fresh pairs both builds saved 47, one remained unresolved and friendly damage fell 362 → 232 HP. The native fixture’s varied rescue series improved from 155 to 160 of 400 with everyone standing, but the wounded-helper case fell from 96% to 92%. The updated [coordination report](../blackwood-decisions/COORDINATION.md) reflects these tradeoffs. I made the native observer face staged sightings explicitly, added rear cue checks and preserved the 24,000-decision reference. The native rerun passed the decision, encounter and coordination checks.

| Serial replay on four matched full rooms | Before | After |
|---|---:|---:|
| Ticks / mean CPU ms | 45,732 / 2.29 | 48,256 / 2.21 |
| Median room p99 / worst tick, ms | 10.43 / 37.4 | 11.10 / 44.1 |
| Ticks offering sites / mean CPU ms | 651 / 13.08 | 649 / 13.26 |
| Median room p99 on site ticks, ms | 28.70 | 33.62 |
| Ticks over 50 ms | 0 | 0 |

All eight replays matched all non-timing fields. The concurrent runs used unequal machine load and were excluded from this comparison. The mean tick cost was similar. Tail times rose, especially on spawn-site ticks. These include ordinary simulation and Director callbacks. The gameplay workloads differed, so the table cannot isolate the cost of a visibility ray or predict browser FPS. The [runner timing checks](running.md) use a separate serial opening sample.

## Human playtests to prioritize

1. Play a crowded simultaneous defense and a late approach with the same kits. Check whether the slam warning, exit lanes and time to revive remain readable while returning fire. Record the original down source separately from wipes.
2. Try a silent approach behind a CPU at 8, 9 and 20 units, then fire nearby and move behind cover. Check the abrupt distance boundary, rapid cue response and whether CPUs forget visible threats too readily after turning.
3. Try the same shotgun exchange along perpendicular streets and guard an active revive. Watch for friendly hits, particularly against a single pursuer. Test whether short, clear retreats still allow a pickup and a return to the squad.
4. Capture browser frame intervals during dense Director offers and a late defense. Verify the observed tail cost on a real device. Keep the additional running percentage disabled during these checks.
