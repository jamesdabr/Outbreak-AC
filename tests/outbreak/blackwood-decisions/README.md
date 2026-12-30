# Blackwood Solo bot decisions

[Current decisions](RESULTS.md) · [Earlier decisions at 95fb552f](BASELINE.md) · [Live judgement rules](../../../source/src/solodecisions.h)

The tests exercise the Blackwood Solo decision tree for Squads and Rogues. The four profiles have different engagement ranges, retreat thresholds, rescue safety margins and willingness to share supplies. The bot reassesses the current situation each time it thinks. These tests add no relationship memory or training.

## Changes you can reproduce

- In S01 and S08, all four healthy rifle users engage two or three approaching Walkers with an armed ally nearby. A dry rifle, a loaded backup and low health are tested separately.
- In S07, adding a second visible pack across the escape lane changes the destination. The bot still checks the map for a walkable first step.
- In T04, swapping roster positions no longer switches which casualty gets help. Both arrangements lead to the urgent patient in reach. An accepted revive uses only the remaining channel time.
- In T06, at 79 HP, three profiles leave the nearby kit for a teammate at 11 HP. Opportunistic pursues it. An unarmed bot can now seek a visible dropped gun before it comes into pickup range.
- In E09, the bot defends the exit once the pursuers are gone. Previously, a retreat could outlast the match.

All four styles now agree on a full tactical decision in 26 of 40 cases, including timers. They agree on the action name in 35 cases. In I05 the unarmed Aggressive CPU looks for a gun. In E05 every profile defends without firing at a neutral rival when both can leave.

## P4 CPU PvP

[Encounter rules](../../../source/src/solorelations.h) run after [the visibility scan](../../../source/src/solofactions.h). Only trusted teammates or pact partners within 32 units who can see the CPU and are ready to fire count as backup. The CPU groups visible rivals by squad or pact and counts nearby drawn weapons. A direct attacker has target priority for four seconds. The existing one-minute grudge still applies, and an imminent infected attack can interrupt the exchange.

- **Gather** allows neutral survivors to pass. An aggressive CPU may open fire within 12 units of a rival when both are at the same supply hub.
- **Make the Run** gives the four profiles different reasons to contest a supply hub, live cache, usable terminal or publicly announced candidate. An outnumbered CPU can step away. A CPU engaging a rival can approach diagonally, strafe or open a gap while facing its target.
- **Extraction** compares remaining seats with standing survivors. Local numbers, reputation and proximity to the ring influence who shoots first. With one seat left, even a cautious CPU contests a rival in the ring. Boarding still takes priority and restricts fire to rivals within eight units.

The [PvP checks](cases.cpp) hold positions fixed while changing the candidate list, a cache, terminal availability, backup, sightlines, time since damage, seat count and pact status. The [room results](PRESSURE.md#cpu-firefights) count distinct pairs and exchanges across the full match.

### Matched Blackwood rounds

We ran the same six seeds per mode on `fb3a1a15` and the P4 build `5fe876bc`. The exit matched in every pair. Use the [pressure study commands](#reproduce) with the current recorder and each version of the engine to compare builds. The earlier [retreat study](COMPARISON.md) used a different baseline.

| Across 12 rooms | Before | P4 |
| --- | ---: | ---: |
| Rival pairs during Gather | 329 | 81 |
| Rival pairs during Make the Run | 668 | 728 |
| Midgame pairs first engaging near a site | 85 | 209 |
| Midgame pairs firing both ways | 514 | 546 |
| Rival pairs during Extraction | 417 | 338 |
| Entered the ring | 207/260 | 236/260 |
| Escaped in Squads | 9/80 | 13/80 |
| Escaped in Rogues | 30/180 | 62/180 |

Boarding opened in all 12 rooms on both builds. More Rogues reached the ring and escaped, while Squads ring entries were almost unchanged (67 to 66). The next human playtest should check whether the extra survivors make the defense feel contested or fewer firefights make boarding too easy. The sample includes CPU opponents only. Each pair counts once per room and phase, even after redeployment. See [the measurement definition](PRESSURE.md#cpu-firefights) for how location and fire attempts are counted.

## Retreats and extraction

The CPU weighs pursuit, contact time, health, armor, rounds already loaded in either firearm and a nearby ally's ability to cover it. Each long retreat has a fixed deadline. A change of route cannot renew it. Before the exit is public, a survivor can continue moving clear of a real pack beyond the 25-unit pressure scan, then regroup for up to four seconds.

Once the exit is announced the CPU steers around infected while aiming independently. It uses the public hold clock and estimated travel time to increase urgency if its margin runs short. The following cutoffs are the latest each behavior can start.

| Time left | Movement and defense |
| --- | --- |
| 04:00 | Prefer fallback routes toward the exit. Limit a retreat to 2.5 seconds and keep healthy defenders in the ring. |
| 03:00 | Limit retreats to 1.6 seconds and shorten supply detours. |
| 02:00 | Limit retreats to 0.9 seconds outside the ring. Only unarmed survivors seek supplies. |
| 01:00 | Stop long retreats and supply detours. Keep dodging and shooting on the way in. |
| 00:30 | Accept tighter gaps between infected on approach. |

When boarding opens, the existing boarding and rescue checks still apply. A CPU making little progress for 3.5 seconds can temporarily avoid a failed waypoint. Off the navigation grid, it also checks the ground for a walkable detour. The decision tests cover retreat expiry, urgency, flanking, a blocked route and an obstructed building approach.

## Moving encounters

The optional `--encounters` run adds 40 short situations in [encounters.h](encounters.h). With `--out`, it writes their descriptions to `scenarios.csv` and the results to `episodes.csv`. Standard conditions use 100 seeds per profile. The other four conditions each reuse seeds 0–24 with one changed assumption. Each column uses eight equally weighted situations. The run checks 32,000 unique keys.

| Condition | Combat | Horde clearance | Looting | Teamwork | Boarding |
| --- | ---: | ---: | ---: | ---: | ---: |
| Standard | 72.9% | 87.8% | 96.9% | 62.6% | 98.1% |
| Faster Walkers | 76.5% | 25.9% | 96.9% | 46.2% | 78.0% |
| Lower accuracy | 57.0% | 88.1% | 96.9% | 53.5% | 97.5% |
| Slower survivors | 75.2% | 68.1% | 96.4% | 63.0% | 89.0% |
| Six starting rounds | 14.5% | 86.0% | 96.9% | 58.0% | 97.5% |

Combat requires the bot to survive and clear all active threats. A safe disengagement can fail that test. Horde clearance requires no damage and a final gap of at least 25 units. Looting requires the intended recipient to get the item and the bot to survive. Teamwork requires everyone standing, which is impossible in T7 because one casualty is out of reach. Boarding counts only the bot. Check `ally_out` for a companion.

In standard E4, two pursuers start about four seconds away. With 15 seconds left, the bot and its patient boarded together in 400 of 400 runs. With five seconds left (E5), the bot boarded alone in all 400. In E6 the wounded last defender boarded in 340 of 400 runs. In T4 the bot failed to save a wounded teammate from two Walkers in every run.

[The simulator](simulation.h) samples one real bot every 200 ms for 5–16 seconds. It uses scripted actors, simple movement on a flat grid, a shared shot cadence and random hit rolls, immediate weapon equipping, and simplified damage and pickups. It omits the live map, Director, human responses and full ballistics. These percentages describe the selected encounters only. They cannot predict the extraction rate in a full match.

## Two-bot coordination

[Recorded comparisons](COORDINATION.md) · [Scenarios and experiments](coordination.h) · [Validation and scoring](coordination.py)

Use `--coordination` to run two autonomous Squads bots for nine seconds. P2 reuses the positions and Walker targets from T4. In T4 the wounded teammate stands still. In P2 that teammate can move and shoot. The two tests also differ in slot assignments and seed coverage. Use the matched comparisons within P2 to estimate a rule's effect.

Both bots run the live decision tree every 200 ms. The **Current** column reports its decisions directly. It includes the changes to target selection, retreat steering and revive safety. The other columns apply additional command overrides to that same tree. Use the [earlier results at c0c6cce9](https://github.com/jamesdabr/Outbreak-AC/blob/c0c6cce9/tests/outbreak/blackwood-decisions/COORDINATION.md) for a comparison against the previous live rules.

The live rules favor unclaimed targets when threats are similarly urgent. A wounded CPU can bias a safe escape step toward a visible armed ally. At close range or between packs it keeps the normal evasion logic. A helper can finish an accepted revive under cover or risk a survivable hit near the bleed deadline. A new attempt still passes the normal safety checks. The [decision checks](cases.cpp) exercise those rules without simulator overrides, including interrupted aid, hostile fire, blocked shots, special infected, unarmed guards and pacts.

| Rule | What changes |
| --- | --- |
| Current | Use the two bots' own commands. |
| Retreat | Below 35 HP with a pursuer within 19 units, favor steps that increase clearance while staying near a visible armed partner. |
| Cover | When personal danger allows, shoot the nearest imminent visible attacker of a wounded or reviving partner with a clear firing lane. |
| Both | Combine Retreat and Cover. |
| Split | Add a preference for an unclaimed attacker to Both, using the existing 450 ms cover signal. |
| Finish | Add a willingness to continue an accepted revive to Split if an armed partner has a clear shot at the lone pursuer and is free of pursuers. |
| Deadline | Change only whether to continue an accepted revive. With at most 4.5 seconds to bleed-out, an armed partner and enough time, estimate incoming hits and require a health reserve after finishing. |
| Combined (`risk` in the CSV) | Apply Deadline if Finish would still abandon the revive. |

The health reserves for the deadline decision are 14 HP for Aggressive, 50 for Cautious, 75 for Opportunistic and 28 for Objective. They deliberately vary willingness to risk injury. The helper estimates incoming hits without counting armour or assuming a teammate will land a shot. One visible Walker hit costs 14 HP in the model. A helper can take a nonlethal hit while reviving. A stopped revive loses progress, and a second helper cannot stack progress.

Each profile uses 50 seeds with both assignments of the injured or forward bot to slots 1 and 2. The two bots share their squad profile as in the game. Slot 1 thinks first and can signal its target to slot 2. Slot swaps also change leadership and sidestep direction. They test sensitivity to the combined effect. The bots have separate weapon clocks, movement inputs and shot rolls. Within each matched comparison, speeds and each role's random streams stay fixed across rules. Shots resolve against the same positions before movement, at most once per 600 ms per shooter, with 65% accuracy. Each bot begins with 30 rounds. Fast Walkers use 8.32 units per second instead of 5.2 before seeded speed variation.

P1–P10 test survival and threat clearance. R1 starts with two potential helpers. R2–R9 start with one just-accepted revive and zero elapsed progress. A third survivor in slot 0 is the patient and stays still after rescue. R9 varies the helper's health from 14 to 100 HP, time to bleed-out from 3.2 to 6 seconds, the partner's position, and the positions of one or two Walkers. The same 50 layouts repeat across slots and profiles. Treat these as controlled comparisons on a flat floor. New casualties leave the simulation, and the test omits further rescues, player reactions, obstacles, the Director and full combat physics.

The runner verifies every matching key, the quiet rescue, inactive rules in healthy controls, legal intervention counts and the recorded report. With `--out`, inspect `pair-scenes.csv`, `coordination.csv` and `coordination.md`. The opening actions are the native choices before each bot's own experimental adjustment. A negative `revive_ms` means no completed revive. A simultaneous request at the same target can be useful concentrated fire, so the test scores the outcome separately.

## Replay

From the repo root, use Python 3 and a C++17 compiler. The default is `g++`. The native executable and extracted source live in a temporary directory.

```sh
python3 tests/outbreak/blackwood-decisions/run.py
python3 tests/outbreak/blackwood-decisions/run.py --out /tmp/blackwood-decisions
python3 tests/outbreak/blackwood-decisions/run.py --sanitize --out /tmp/blackwood-sanitized
cmp /tmp/blackwood-decisions/traces.csv /tmp/blackwood-sanitized/traces.csv
python3 tests/outbreak/blackwood-decisions/run.py --encounters --out /tmp/blackwood-encounters
python3 tests/outbreak/blackwood-decisions/run.py --coordination --out /tmp/blackwood-pairs
```

The runner also checks close-range spacing, teammate and pact eligibility, idle wandering against obstacles, instant weapon selection, reload cancellation, pickup reach and spread recovery. It checks coverage and unique trial keys, compares the generated tables and full trace digest with [RESULTS.md](RESULTS.md), and fails on a difference. A match means the recorded behavior was reproduced. It does not judge whether a decision was good. Use `--out` to retain the observed report and CSV even when comparing a changed tree. The explicit `--record` option replaces the reference after review, including [COORDINATION.md](COORDINATION.md) when paired with `--coordination`. The exact digest includes rounded movement and can depend on the compiler and math library.

## How the snapshot test works

- [run.py](run.py) builds a probe with `OUTBREAK_BROWSER_SOLO`. It takes the complete `solo::think` body and supporting functions directly from the checkout. The production headers supply squad planning, rescue, pressure, combat, navigation, factions and pacts. Source boundaries are identified by text, so edits to the headers may require updating the extraction points.
- [cases.cpp](cases.cpp) resets a focal bot in client slot 1 for each trial. The four styles share the situation, slot, site rank and seed. Production style-specific departure times and jitter remain active. Seeds 0–99 drive a local random stream. The 16,000 primary trials give each situation equal weight. The 8,000 paired controls are excluded from the personality agreement rates. These rates describe this set of situations and cannot estimate how often the behaviors occur in live rounds.
- [fixture.h](fixture.h) supplies the roster, clock, inventory state, event sinks and collision checks. Local geometry is a 35×35 grid with six-unit spacing and scripted obstacles. Other actors are placed by the scenario. There is no full map, Director spawn cycle, live physics, damage resolution or multiplayer simulation. Unused engine operations that would require more simulation abort if reached.
- Each row records the final decision at a fixed observation. I03 has five prior observations and E09 has one. I02 supplies a human gunshot and a dead Walker as cues, without attributing a kill. I05 runs the normal nearby pickup check. I08 and I10 start with a forced pact to isolate partner behavior, including for Aggressive, which ordinarily offers no pact. A firing request, revive intent, movement input or boarding decision does not establish a hit, rescue, arrival or extraction.
- [report.py](report.py) compares action, shot target, equipped weapon, inventory action, patient, revive intent, loot, prompt, partner and retreat timers per matched seed. The movement comparison adds relative goal coordinates and the horizontal movement command scaled by 100. A zero goal can mean no goal was assigned. The CSV uses `variant=0` for the primary case and `1` for its paired control. Client 0 is the human. Absent targets are recorded as `-1`. Loot IDs below `-1` identify dropped firearms. Times are in milliseconds. The prompt is a UI option for the human, separate from joining a pact.

## Pressure study

[Measured decisions, approaches and full rooms](PRESSURE.md) record P4 at `5fe876bc`, with the previous 384 common infected limit. Use that revision to reproduce the report. The current harness uses a 12-minute clock and the larger population. Both changes affect comparisons with that baseline. The [comparison](COMPARISON.md) uses the collision fix at `b75dba70` as the baseline. The study separates a CPU’s first order, its subsequent movement and the outcome of a full match.

### Reproduce

Run at the repository root with the browser toolchain active. The recorded build used Emscripten 7.0.0, Node 26.13.0, GCC 13.3 and Python 3.12. Use a fresh directory to keep large traces out of the repository. Each match needs its own process to reset engine globals. The commands run locally without a browser or listening socket.

```sh
set -e
work=$(mktemp -d)
lab=tests/outbreak/blackwood-decisions
python3 -B "$lab/run.py" --pressure --out "$work/native"
python3 -B -m services.match.build "$work/engine"
for mode in squads rogues
do
    for seed in 11 12 13 14 15 16
    do
        node "$lab/round.cjs" "$work/engine/engine.cjs" "$work/rounds" "$mode" "$seed"
    done
done
python3 -B "$lab/study.py" "$work/native" "$work/rounds" > "$work/observed.md"
diff -u "$lab/PRESSURE.md" "$work/observed.md"
```

To replay one room, run the same command with another output folder and compare the two JSON files. The engine clock is fixed per seed. The Director receives a separate reproducible seed. Changing the game, compiler or build options may change a trace.

### Controlled decisions

[pressure.h](pressure.h) uses the production decision functions with controlled inputs. The 102,400 main cases cross both modes, four profiles, eight times remaining, ten Walker counts from zero to 100, five ally states, four pack placements, four Walker behaviors and two layouts. The open and doorway layouts share a 101×101 navigation graph with six-unit spacing. An ally is a teammate in Squads or an existing pact partner in Rogues. The profiles are assigned explicitly.

The extra 19,840 observations vary distance to the exit, number and spacing of partners, pending returns, health, weapon, ammo and a rival’s recent conduct. Synthetic exit gaps of 500 units extend past the test graph and only probe the first command. `states.csv` records placed Walkers, the actual visible count within 25 units, how many are chasing that CPU, and the resulting order, movement, aid and shot request. Adding distant Walkers need not change the local count.

### Moving trials

The focal bot starts with 100 HP, no armor, a 30-round rifle, no reserve and a knife. The ally, when present, follows its own decisions with the same profile. Each trial starts with enough seats and one group. Identical seeds keep the shot rolls matched. The clock and existing defense credit vary together.

| Time remaining | Defense left | Observation window |
| --- | --- | --- |
| 04:00 | 60 seconds | 90 seconds |
| 01:00 | 20 seconds | 60 seconds |
| 00:30 | Already open | 30 seconds |

Commands, Walker tracking, gait, wound alerts, attack reach and the defense clock come from the game. Trials use a 200 ms step, immediate turns, a fixed survivor speed of 16 units per second and a simplified 65% rifle hit roll for 22 damage. Walkers have a 400 ms windup. The floor has no collision response, opponents, new spawns, special infected or pickups. Lethal damage ends an active bot’s trial. A partner who starts down can be revived. Observations stop when the focal bot boards, dies or reaches the time limit. Ally outcomes are measured at that point.

Use `progress.csv` to compare time to the ring and retreat behavior. The first 15 seconds stay inside the graph. Later movement can go beyond the graph and is flagged in `outside_grid`. The model lets bots dodge far too easily to estimate real Walker damage or set game balance.

### Full Blackwood rooms

[round.cjs](round.cjs) runs the production WebAssembly match authority, generated Blackwood map and routes, Director, physics, damage, player combat, revives and extraction at 50 ms per tick. The two human slots disconnect after one tick, leaving 14 CPUs in Squads and 30 in Rogues. This removes idle human targets and leaves the first squad short. These runs omit live human decisions, browser rendering and networking. Each process starts without saved rotation history.

Each room JSON has the seed, Director seed, site, capacity, winners and five ordered traces. Times are milliseconds elapsed. An early finish can jump directly to the results timestamp. Missing time is never filled with duplicate positions.

| Array | Fields |
| --- | --- |
| `decisions` | time, CPU, action, visible infected within 25, chasing, nearest distance, ammo, leader gap |
| `moments` | time, defense remaining, boarding open, CPU list. Each CPU has ID, faction, life, HP, gun, X, Y and movement input |
| `events` | time, kind, actor, target, value, detail. Presence events carry occupancy and remaining defense time. `cpuAim` records target distance and a return-fire flag. `stance` and `reputation` track squad decisions |
| `waves` | time, common infected, special infected, accepted orders, accepted horde or overrun orders |
| `missions` | time, event, survivor, site, value. The opening `ops` entry gives the recon and supply districts. A `taken` entry at sites 0–3 is a cache claim and 4–6 is salvage. |

Life codes are 0 standing, 1 downed, 2 eliminated, 3 extracted and 4 returning. The movement flag records a command. Use successive coordinates to measure progress. [study.py](study.py) validates coverage and room consistency, writes `rooms.csv`, `bots.csv` and `pvp.csv` beside the native traces, and prints the report. The stalled-bot check uses horizontal positions rounded to hundredths. It cannot resolve a particular obstacle or a height mismatch.
