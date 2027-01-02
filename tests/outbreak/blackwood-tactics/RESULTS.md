# Blackwood Solo tactics results

**Squads pick their fights better and downed teammates can move to safety. Extraction still depends heavily on the situation.** In 28 complete matches, the same number of survivors got out. Revives during ordinary play remain rare.

| In complete matches | Before | After |
|---|---:|---:|
| Follower time more than 42 units from leader | 81.0% | 76.9% |
| Mean leader distance | 215.5 | 191.0 |
| Matches with a squad wipe in the first minute | 7 of 28 | 3 of 28 |
| Downs with a standing teammate within 6 units | 74 of 1,588 | 90 of 1,631 |
| Rescue assignments / cancellations | 17 / 16 | 36 / 34 |
| Revives started / completed | 5 / 1 | 10 / 2 |
| Matches with someone extracted | 10 of 28 | 12 of 28 |
| Survivors extracted / seats available | 31 of 200 | 31 of 212 |

The first 16 matches fell from 21 extractions to 16. The 12 additional matches went from 10 to 15. Follower separation fell in both groups. The main obstacle to a rescue in a real match is getting someone there safely. Only 32.3% of downs even had a standing teammate within 65 units, and 38.9% of recorded finishes came within two seconds. A revive needs three uninterrupted seconds. The full matches still recorded 1,628 deaths including repeated lives, up from 1,586. Friendly damage rose from 1,905 to 2,686 HP. Those are costs worth tracking.

## 1. When to stand and fight

Previously, several loaded teammates nearby counted as a single yes or no. In the opening five-Walker encounter, one bot fled after 50 ms while two others covered. As the Walkers switched targets those bots also fled. The same squad could clear the pack.

The change uses the existing pressure scan, contact time, health, armor, ammunition, visible support and rival threat. A healthy, equipped bot with two ready teammates can keep shooting against a small common pack. A charge, injury, special, crossfire or depleted gun still changes its options. Escape routes favor a visible squadmate's safe direction, with room to dodge. Separated followers can angle back toward their known leader. After breaking contact, a leader can give the group three seconds to close up.

| Across 120 encounters with 480 squad members | Before | After |
|---|---:|---:|
| Long retreat starts against five Walkers, eight rooms | 21 | 2 |
| Members who started one in the first second | 10 of 32 | 0 of 32 |
| Starts with three rounds each / with thirty Walkers | 41 / 82 | 41 / 83 |
| Starts with two wounded / with armor added | 34 / 24 | 12 / 0 |
| Starts against running Walkers / with a Stalker added | 26 / 39 | 3 / 32 |
| Newly isolated members | 63 | 50 |
| Mean widest gap | 69.1 | 61.0 |
| Squads reunited after a split | 47 of 85 | 50 of 83 |
| Median time among those reunions | 6.2 s | 5.0 s |
| Moving in compatible directions during joint retreat | 78.6% | 80.0% |
| Restarts within 1.5 seconds | 98 | 91 |
| Cleared together after a retreat | 68 of 112 | 43 of 85 |
| Caught before a clean break / lacked a clean break at cutoff | 4 / 33 | 3 / 36 |
| HP lost while fleeing / total HP lost | 435 / 2,551 | 574 / 2,514 |
| Standing / dead at cutoff | 466 / 13 | 468 / 11 |
| Infected killed / members killing again after a break | 432 / 110 | 463 / 82 |

All 40 ordinary Walkers died in both sets. Holding ground cost 22 HP across the eight updated rooms, up from zero. When a horde arrived during a rival fight, 29 of 32 remained standing, up from 27. All eight squads killed the new attacker after a scripted break in both builds.

**Coordinated escape still needs work.** Fewer easy fights now enter the retreat group. Even comparing the same hard layouts, squads clearing together went from three to two against the frontal horde and stayed at two against the pincer. Every bot cleared the cabin's south edge, but time far from the leader rose from 17.1% to 24.6%. A forced early regroup in a trial version produced 92 isolated members. A rigid cooldown stopped repeat retreats but left 73 members isolated. At the cutoff one bot was still down in the frontal case and one had died in the pincer case. Both experiments were discarded.

## 2. Can a downed bot help its rescuer?

The old CPU loop cleared a downed bot's movement every tick. The updated bot checks eight short walkable paths and the option to stay still. It can crawl toward a visible trusted teammate, away from an attacker or across a recent firing lane to cover. It rejects paths that close on visible infected. A rescuer in range stops the crawl. Movement uses normal crouched crawl physics. Peak observed horizontal movement was 0.1761 units in 50 ms. Across all supported cases the original casualties lost 3,902 HP after going down, compared with 1,572 HP in the updated rooms. Damage, revive time, bleed time, protection and human input rules are unchanged.

Standing teammates can cover a threatened casualty, fire while falling back and hold a safe firing lane while clearing a blocked approach. The existing system still assigns a single helper, checks danger again and can cancel or retry. The 240 rooms include 184 with CPU helpers and 56 isolation or stationary controls. The following rows track the same 200 initial downs with helpers at each cutoff.

| Window | Revived before → after | Died before → after | Still down before → after |
|---|---:|---:|---:|
| 10 seconds | 112 → 115 | 73 → 13 | 15 → 72 |
| 30 seconds | 123 → 138 | 75 → 22 | 2 → 40 |
| 60 seconds | 124 → 141 | 76 → 59 | 0 → 0 |

By 60 seconds, 152 casualties received assignments, up from 143. Accepted holds reached 149 casualties, up from 140. All 141 rescued bots were standing at the cutoff. None of the 232 initial helpers in either version went down. No patient gave movement input during accepted aid. The recorded interruptions in each build coincided with eight retreats, 16 retry states and 13 unsafe decisions. These are observed states at release. They do not resolve every cancellation reason.

- **Clear approach.** From 37 units away, median recognition stayed at 0.05 seconds. First reach fell from 2.10 to 1.75 seconds as the patient crawled 6.3 units on average. All eight were revived. One rescuer still saved all 16 casualties in the two-down serial test.
- **Three Walkers.** With one helper, no holds completed by ten seconds in either version. By 60 seconds the count rose from three to five of eight. With three helpers, all eight were rescued in both builds and median completion fell from 7.55 to 6.35 seconds. When one Walker interrupted a quiet hold, the group recovered all eight by 30 seconds. With a distant helper and a Stalker, saves rose from two to four.
- **Suppressing threats.** Across helper rooms the guard assignments rose from 57 to 62, while measured guard shots fell from 48 to 43. Helpers killed 159 infected while a patient was down, up from 83. Longer exposure creates more opportunities. This does not establish better accuracy or a deliberate interception for each kill.
- **Rifle fire.** At the crate edge all eight isolated bots broke sight and avoided 28 HP of damage versus stationary controls in the first ten seconds. With a helper in the open lane, all eight were rescued by 60 seconds, up from zero. The shooter fired along a fixed lane. A mobile opponent could reacquire the target.
- **Limits.** With twenty Walkers, neither one nor three helpers completed a rescue. Both low-ammo cases together fell from one save to zero in 16 rooms. Patients sometimes crawled over 200 units without a rescue. Deaths from bleeding rose from one to 35 as deaths from direct attacks fell from 75 to 24. When surrounded, all eight held still. In the isolated Walker control, fleeing bought time but could bring the Walker to the last teammate. At seed 0 the inactive teammate fell at 32.4 seconds and the squad wiped.

The existing 294 human-patient trials matched exactly outside the three CPU guard layouts. The single-Walker guard saved 14 of 14, up from 13. The four- and six-Walker layouts stayed at 14 and nine saves. The human bleed control still ended at 60 seconds.

## 3. What happens at extraction?

All three supporting bots could previously follow an outside casualty and leave the ring empty. The assigned helper can still go. Defenders already inside now stay available to hold the ring and shoot from it. When both the defense clock and the actual round deadline are tight, defenders move within boarding distance before the opening. The server still controls when a seat is awarded. They avoid a distant new duel while staging or under imminent, shootable pursuit and can return direct fire.

**The two precise failures improved.** In 32 outside rescues during a revealed defense, all 32 patients survived in both builds. Delayed openings fell from 28 to zero. The median delay fell from 3.7 seconds to zero. In the separate one-second boarding window with warning, 96 of 96 standing defenders boarded, up from 72. Both builds declined the infeasible outside rescue. Starting with boarding already open and only one second left gave no preparation time. Both got just 9 of 24 aboard.

| Time until earliest opening, 128 rooms per row | Seats before | Seats after | Revives before → after | Delayed openings before → after |
|---|---:|---:|---:|---:|
| 90 seconds, including 30 before the reveal | 465/688 | 467/686 | 115 → 124 | 101 → 87 |
| 60 seconds | 410/688 | 383/688 | 49 → 61 | 19 → 13 |
| 30 seconds | 416/688 | 392/688 | 45 → 57 | 15 → 8 |
| 15 seconds | 469/688 | 455/688 | 32 → 41 | 10 → 2 |
| 5 seconds | 603/688 | 605/688 | 24 → 25 | 8 → 1 |
| Already open | 684/688 | 684/688 | 22 → 22 | 0 → 0 |

The regular cases allow three minutes after the projected opening. The seat offer can change before reveal. The one-second tests add 40 rooms separately. Delays count only rooms that opened.

**The broader timing test regressed.** Across all 808 rooms, 3,091 of 4,286 seats filled, down from 3,128 of 4,288. The candidate boarded more in 120 rooms, tied in 566 and boarded fewer in 122. Revives rose from 287 to 330. Squads with a standing or extracted member fell from 1,042 to 1,036 of 1,336. Squads losing three members within five seconds rose from 288 to 301. Twelve rooms never opened, up from seven.

- Fighting two rivals from three sides fell from 220/384 to 206/382 seats. A wider rule for ignoring rivals under pursuit had fallen to 184/384 and was rejected. A squad arriving late improved from 218 to 226 of 288 seats.
- On the same two-squad crossfire layout, seats fell from 184 to 172 without specials, 178 to 160 with Predator, 173 to 153 with Apex and 164 to 152 with both. The runner experiment rose from 165 to 174. Each offered 288 seats. These are different starts from the integrated endgames below.
- Time contested averaged 5.8 seconds in both builds. Standing defenders returning after leaving went from 567/616 to 460/501. Long-range aims unrelated to a recent hit fell from 9,482 to 8,700. These are candidates for review, since grudge or seat pressure may justify a shot. Sight breaks rose from 3,116 to 3,351. Either side can break sight.
- Standing defenders stranded at timeout with a seat available fell from 39 to 15. Walker finishes fell from 408 to 227, other infected finishes from 58 to 41 and rival finishes from 130 to 128. Bleed deaths rose from 239 to 377 and squad-wipe deaths from 1,050 to 1,135. A finish can have a different source from the initial down.

## 4. Independent checks

The integrated endgame lab ran five layouts with six variants on 12 seeds, then repeated the ordinary-gait Predator and Apex combination on 24 additional seeds. These rooms start near the final defense and run until the server resolves them. The added seeds went from 284 to 324 occupied seats out of 744. The original 60 matching rooms went from 148 to 171 of 372.

| All 180 integrated endgames with both threats | Before | After |
|---|---:|---:|
| Seats filled | 432/1,116 (38.7%) | 495/1,116 (44.4%) |
| Nobody extracted | 28 | 15 |
| Boarding opened | 160 | 172 |
| Revives | 29 | 52 |
| Multiple squads got out | 47 | 54 |
| Four or more deaths in five seconds | 118 | 115 |
| Two squad wipes in five seconds | 20 | 11 |
| Mean contested time | 23.1 s | 24.4 s |

All 180 admitted Apex per build. Apex attacked in 156 baseline and 153 candidate rooms. The gain varied by treatment. On the original 60 rooms per variant, seats went from 204 to 218 with ordinary Walkers, 212 to 194 with Predator alone and 160 to 165 with Apex alone. The experimental 10% and 15% running arms went from 135 to 146 and 160 to 169. Each variant offered 372 seats.

## Scope and verification

The three investigations used existing decision branches and shared threat observations. A new global pressure mode was unnecessary. The candidate adds no production trace stream, remote knowledge of hidden attackers, health boost, inventory change, forced revive, population change or early boarding grant.

- The [reproduction guide](README.md) lists starts, tools and checks. The baseline includes prior local gameplay work. Decisions can diverge after the first changed action. Each room is one observation. Repeated maps and short scripted encounters limit generalization. The samples do not establish a universal increase in survival or extraction.
- The native decision checks passed, including 24,000 coordination traces. The coordination snapshot was updated after inspecting the changed outcomes. Focused comparisons check matching rosters and intervention histories. All 10- and 30-second rescue histories matched the corresponding prefixes of the longer runs.
- Four alternating serial replays per build matched their original gameplay results field for field on identical maps and routes. Mean headless tick time was 1.83 → 1.67 ms, median room p99 was 9.78 → 7.70 ms and mean time on ticks offering spawn sites was 11.09 → 10.28 ms. One candidate tick took 50.94 ms, versus no baseline ticks over 50 ms. This small run does not measure browser frame times, rendering or GPU load.

**Next priority.** Investigate why helpers lose contact during a long withdrawal and why squads defending for 15–60 seconds leave fewer standing survivors to board. Keep the existing checks for suicidal rescues and immediate danger.
