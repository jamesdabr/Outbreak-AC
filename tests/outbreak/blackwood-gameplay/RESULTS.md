# Blackwood Squads gameplay study

**The clearest improvements were fewer immediate Walker finishes and fewer missed weapons during a retreat. Autonomous rescue remains rare.** The evidence supports further human playtesting with the current damage, health, population, revive and extraction settings.

The starting observation was one completed 9:30 round, Director seed 2917750558, WASM `74d5ccbdd6f4`. It recorded 57 downs, 47 finishes, no revives and one extraction. The human inputs and exact world history are unavailable. The experiments use controlled starting conditions against repository revision `10ed582b`.

## Approach and implementation order

Six parallel investigations used the existing [native decision fixture](../blackwood-decisions/README.md) and the [embedded game authority](../../../source/src/matchauthority.h). The native fixture isolates the CPU policy and uses simplified movement and combat. The embedded tests load real collision, routes, inventory, damage, life transitions and the [JavaScript Director](../../../apps/player/director.js). Focused tests stage the relevant actors. Full rooms allow natural placement, orders, weapons, combat and extraction. See [commands, cases and conventions](README.md).

The baseline put the initial problems in perspective. Only 44 of 971 downs had a standing teammate within six units at the end of that tick. Of 787 observed splits before extraction, 403 started in horde fallback and 184 while finding a firearm. These are action labels at the crossing. They suggest where to intervene but cannot establish the cause of every split.

| Priority | Finding and retained change | Constraint or risk |
|---|---|---|
| 1. Retreat and rearming | A CPU could run past a reachable gun and count a long interruption as failed search progress. [Pickup handling](../../../source/src/solohandling.h) skips empty discards for CPUs. A dry bot can fill a free slot while fleeing. A new retreat clears the active search target and preserves known exclusions. | No new ammunition, stationary swaps during flight or changes to human pickup rules. |
| 2. Formation | [Movement](../../../source/src/outbreaksolo.h) can aim directly at a visible, walkable regroup slot on almost level ground. [Fallback](../../../source/src/solosurvival.h) rewards steps toward a visible armed teammate only when the step gains distance overall and closes on no observed attacker. | Applies before extraction in Squads. Immediate threats retain priority. No faster movement, new path searches or compulsory following. |
| 3. Downed survival | [Walkers](../../../source/src/soloinfected.h) queued chest-height swipes on a standing victim and hit the lower body after a down. Lock the attack height at windup. The old swing misses and consumes its cooldown. | New low attacks, other infected, gunfire and squad wipes still work. Check extra time spent waiting while downed. |
| 4. Rescue | [An accepted hold](../../../source/src/solosquad.h) could be cancelled at the eight-unit warning boundary despite sufficient time. Compare contact with the remaining hold and existing margin for one Walker. Guards check both possible spread paths across an accepted helper, preserving a clear shot at the helper's sole attacker. | Initial rescue checks, lethal cost, exposure, direct friendly obstruction, normal spread and actual friendly fire remain. |
| 5. Brute | A clear sightline over a crate could trigger repeated charges into it. Probe the first three 0.3-unit steps with the existing collision helper before committing. Pursue around a blocked start. | No extra pathfinding, homing after the roar, damage, population or cooldown changes. |
| 6. Pacing | Reproduce both competitive and infected-driven collapses. Keep the current extraction, return and wipe rules. | Early eliminations, empty seats and concentrated pressure need monitoring across more layouts and real players. |

## Focused results

Each version produced 3,214 focused case records. Rows can represent multiple survivors. Counts within one scenario share its geometry and should not be extrapolated to the whole map. The final comparison used fixed link inputs and identical seed lists within each suite.

| Measure | Original | Retained changes |
|---|---:|---:|
| Formation, average / maximum gap over 640 trials | 27.8 / 332.6 | 25.2 / 333.5 |
| Follower time beyond 42, 14-Walker obstacle case | 23.6% | 13.4% |
| Already separated during combat, time beyond 42 | 34.3% | 33.7% |
| Reserved formation seeds 40–47, time beyond 42 | 10.4% | 8.1% |
| Reserved seeds, unresolved retreat splits / reversals | 55 / 151 | 38 / 103 |
| Reserved seeds, recovered splits / all splits | 339/445 | 220/280 |
| Reserved seeds, mean duration of recovered splits / blocked steps | 5.24 s / 27 | 6.08 s / 45 |
| Loaded under pressure, interrupted search or escape | 14/24 | 24/24 |
| Same cases, mean observed time dry, including cutoff | 45.5 s | 3.12 s |
| Same cases, missed in-range decision samples / skips | 61 / 31 | 0 / 0 |
| Mixed empty and loaded drops, median dry time | 1.15 s | 0.80 s |
| Blocked gun skipped and alternative acquired | 8/8 | 8/8 |
| Surrounded returns ending in death | 8/8 | 8/8 |
| Six simultaneous Walkers, distant ally, median down to death | 0.10 s | 1.55 s |
| Six staggered Walkers, same measurement | 1.45 s | 1.45 s |
| Six Walkers with scripted aid after 250 ms | 5/14 saves | 9/14 saves |
| Four Walkers, aid and CPU guard | 10/14 saves, 300 friendly HP | 14/14 saves, 22 friendly HP |
| One Walker, guard and 28 HP helper | 14/14 saves | 14/14 saves |
| Late accepted rescue completed, all profiles | 0/154 | 154/154 |
| Late scenario, all starts including refusals on seeds 40–47 | 0/32 | 25/32 |
| Eight close attackers or insufficient time to beat contact | 0/384 initiated | 0/384 initiated |
| Brute opening hit at the crate / mean first impact | 0/8, 7.39 s | 8/8, 4.02 s |
| Brute opening hit against retreat / timed sidestep | 0/8, 0/8 | 0/8, 0/8 |

**Limits and alternative explanations**

- In the native formation study, both variants ended with 2,496 standing slots out of 2,560 including 64 scripted leader losses. The biggest gain was prevention. The longest gaps and slower recovery of the remaining splits still matter. The two movement changes separately reduced development time far from 11.1% to 10.1% and 10.0%, together to 8.6%.
- Retreat pickup alone recovered all three initial escape trials. Resetting search alone varied across seeds. The combination also recovered all 12 reserved pressure, interruption and escape trials, up from seven. Two-player competition and the incompatible dry gun control retained their outcomes.
- With a distant helper the original median down-to-death times for one, two, four and six Walkers were 5.8, 2.9, 1.45 and 0.10 seconds. The six-Walker case still collapsed at 0.10 seconds from full initial health. The median 50 HP was already committed before the down. In six-seed sensitivity runs, increasing the fresh-down targeting penalty or shortening a revive to two seconds left this at 0.10 seconds. Halving downed Walker damage moved it to 1.53 seconds but also doubled the four-Walker window. The candidate keeps the original targeting weights, timer and damage. Open rifle fire still finished the patient in 0.60 seconds versus 14/14 rescues behind cover.
- All 192 quiet, doorway and multiple-candidate trials per case completed in both builds. Median doorway start was 2.2 seconds, completion 5.2. Combat reached 155 assignments and 140 saves in 192 trials. Retry succeeded after interruption in all 192 trials. The late decision improvement did not change any other rescue case. Follow-up survival beyond the rescue is unmeasured.
- Checking every friendly miss path suppressed close defensive fire. Even restricting it to accepted helpers cost all 92 previously successful standard guard trials in the existing T8 model. In an authority version of T8, saves fell from 14 to 10. The lone-attacker exception restored both controls. It also retained 86 friendly HP lost and three friendly downs across the authority T8 runs. Guards still face genuine risk.
- The Brute's improved crate approach increased average passive-target damage from 28 to 77 HP, versus 84 in open ground. Six of eight crate retreaters were eventually hit after stopping, with no downs. A coarse one-unit probe had failed here. The stationary Stalker pinned eight times for 32 seconds total. Crawlers restrained 16 times for 22.6 seconds. The Apex landed 24/24 stationary attacks versus 18/25 moving. The Screamer redirected 70 assignments in 16 calls in the reserve setup. The eight nearby Walkers dealt 462 HP versus 126 without it after the changes. These effects support keeping the existing spawn counts.

## Complete rooms

Four development inputs and twelve additional inputs covered four generated towns at three densities. Both revisions used the same 16 combinations of town, layout, Director seed and original squad starts. A new process ran each room. Choices can change later random draws. The numbers below describe these runs. Frames, individual deaths and followers within a room are correlated.

An early mixed build linked staged probes into the full-room binary and changed weapon timings even before first contact. Its provisional comparison is excluded. The runner now uses a dedicated match binary even in an all-suite batch. Both versions use that same harness. The 16 full rooms on the retained build ended after 166.4 simulated minutes in total.

| Measure | Original | Retained changes |
|---|---:|---:|
| Follower-seconds beyond 42 | 82.0% | 80.1% |
| Gather only / mean distance over all phases | 76.3% / 220.5 | 70.7% / 209.8 |
| Director formation samples beyond 42 | 78.8% | 77.7% |
| Maximum separation | 999 | 961 |
| Downs / deaths | 971 / 970 | 902 / 902 |
| Finishes within two seconds | 502/890 (56.4%) | 328/830 (39.5%) |
| Downs with a standing teammate within 65 / 6 | 271 / 44 | 270 / 46 |
| Assignments / accepted holds / revives | 6 / 1 / 1 | 8 / 2 / 0 |
| Loaded on initial life | 254/256 | 254/256 |
| Loaded after a return | 588/732 (80.3%) | 543/672 (80.8%) |
| Loaded within 15 seconds of return | 41.8% | 48.7% |
| Observed rearm times, median / p90 / maximum | 14.2 / 66.4 / 196.9 s | 10.2 / 66.6 / 363.8 s |
| CPU shots / infected kills | 43,805 / 11,285 | 42,301 / 10,784 |
| Rival / original-squad HP dealt | 4,157 / 819 | 3,104 / 668 |
| Walker share of infected HP dealt | 95.8% | 95.0% |
| Brute spawns / attempts / HP dealt | 9 / 50 / 240 | 11 / 58 / 320 |
| Rooms with a wipe in the first minute | 2/16 | 4/16 |
| Median time to first squad elimination | 345 s | 214 s |
| Mean standing plus downed at 1 / 4 / 8 minutes | 13.12 / 12.44 / 12.25 | 13.06 / 11.25 / 11.75 |
| Extraction deaths from infected / wipes / bleed / guns or melee | 123 / 48 / 4 / 5 | 116 / 37 / 4 / 5 |
| Most deaths within five seconds during extraction | 5 | 4 |
| Rooms with an extraction / seats occupied | 5/16, 15/122 | 7/16, 20/118 |

The share of fast finishes fell in all 16 rooms. In the twelve reserved rooms alone it fell from 57.4% to 40.5%. The share rearming within 15 seconds improved in 12 of 16 rooms and from 43.1% to 49.2% across the reserved returns. Time far from the leader improved in eleven rooms. The evidence for more successful rescues or reliably fuller helicopters is weak. In the intermediate build with the old Walker swings, fast finishes were 52.2%, there were still four early wipes, zero revives and 21/124 seats filled.

**Where the remaining failures happened**

- All eight new assignments occurred after extraction opened in just two rooms. Trace replays found six abandoned approaches and two accepted holds that stopped after 2.65 and 1.30 seconds. Seven cancellations coincided with seeking cover, one with defending. The trace does not establish whether staying put would have been safe. In particular, the late-hold rule concerns one Walker, while active opposing gunfire is a separate veto.
- Seed 74's longest unarmed interval was CPU 13. At 363.8 seconds, its 404 recorded decision events included 153 horde escapes, 98 weapon searches and 63 regroups. Decision events include both action changes and periodic samples. Track actual reachable stock, interrupted paths and deaths before equipping on the next run. A better median still leaves a long tail.
- In the 16 deliberately crowded finals with zero or 36 Walkers, all had at least eight deaths within five seconds. Rivals caused 201 of 219 downs and automatic eliminations accounted for 189 of 201 deaths. An isolated squad without opposition filled all 32 seats across eight trials. In two-squad finals, 36 Walkers yielded 23/48 seats, adding an Apex yielded 16/48 and live waves yielded 1/48 in both builds. With 72 Walkers seat use fell from 21/48 to 14/48. One squad facing 36 Walkers fell from 11/32 to 7/32. This is a credible pressure regression in those staged encounters. It does not justify a universal change to the clock, spawns or damage.
- The first-minute warning warranted another 32 paired generated openings with fresh seeds 81–112. Rooms with a permanent elimination increased from 5/32 to 7/32, and total squad eliminations from five to eight. Downs were 165 versus 164, deaths 145 versus 153, and 492 versus 494 of 512 survivors armed by ten seconds. Six of the seven affected new rooms were in towns 934 and 92356. No individual seed wiped in both versions. The direction of the change warrants attention, although these small counts and changing encounter paths do not establish a specific cause. Test correlated retreats and the route away from the starting pad before granting additional resources or protection.

## Performance and follow-up

Four full inputs (78, 75, 11, 0) were replayed serially, alternating which revision ran first. They reached peaks of 1,387 Walkers before and 1,308 after. Each replay matched all its original non-timing fields. The profiler times the whole 50 ms authority step, including Director and event callbacks. It excludes rendering. The workload changes as survivors and infected interact.

| Headless measure | Original | Retained changes |
|---|---:|---:|
| Mean update cost | 2.318 ms | 2.426 ms |
| Median of room p99 update costs | 11.68 ms | 11.16 ms |
| Mean update cost with spawn sites offered | 14.28 ms | 13.85 ms |
| Median of room p99 costs with sites offered | 31.74 ms | 34.34 ms |
| Updates with sites offered over 50 ms | 0/639 | 1/651 |
| CPU decision deadline changes per simulated second, all 16 rooms | 57.31 | 51.97 |
| Route goal changes per simulated second, all 16 rooms | 5.83 | 5.28 |

The slowest new site-offer update took 56.0 ms in seed 11. Mean tick cost increased about 4.7%. Both timings and workload varied by input. The four replay inputs had more decisions per second after the change, while the full set had fewer. Deadline and route changes are proxies. The added movement work is bounded by one short roster search on eligible retreat decisions, a sight test and up to three collision probes on an eligible formation step. The Brute probes only before a charge. No additional route searches were introduced explicitly.

The original browser reference remains 119.5 FPS, 8.4 ms mean, 10 ms p99, 4.6 ms simulation/audio during offers and zero of 159 offered-site frames over 50 ms. This study cannot determine whether browser performance changed. Graphics, audio, rendering and population limits are unchanged.

**Next human review**

1. Compare several complete rounds on the same browser, machine and settings. Capture the build hash, seed, town, squad styles, first wipe time, pad and first minute of downs. Record where a human leader stopped or doubled back and whether followers crossed the obstacle.
2. For downed survivors, distinguish attacks already underway, new attacks, rifle finishes, bleed-out and forced wipes. Record a helper's distance, reachable cover, first assignment, accepted hold, interruption reason and both survivors' status five seconds later. Pay particular attention to return fire in the last half second.
3. For any return over 60 seconds without a loaded gun, inspect remaining stock, actual pickup range, active target and retreat interruptions. Check whether arming was recorded after the weapon was usable.
4. Compare extraction arrivals, defense time, initial downs and wipe cascades separately. Look for a surviving teammate unable to reach a crowded ring and for charges that still catch on props.
5. Keep the complete Graphics section, including p99, slowest frames, spawn-site offers and time over 50 ms. Compare like-for-like visible frames on the same device.

The existing native suite matched its 24,000 unchanged decision traces. The 32,000 moving encounters and 47,600 coordination trials ran again. The [coordination report](../blackwood-decisions/COORDINATION.md) was refreshed after inspection. Live success in the varied rescue case R9 changed from 152 to 155 of 400, and the two-fast-Walker pursuit control gained one success. The full updated report reproduced on rerun.
