# Blackwood Solo bot decisions

[Version 1 decisions](RESULTS.md) · [Before Version 1 at 95fb552f](BASELINE.md) · [Live judgement rules](../../../source/src/solodecisions.h)

The tests exercise the Blackwood Solo decision tree for Squads and Rogues. The four profiles have different engagement ranges, retreat thresholds, rescue safety margins and willingness to share supplies. The bot reassesses the current situation each time it thinks. This version adds no relationship memory or training.

## Changes you can reproduce

- In S08, Aggressive and Objective shoot at two approaching Walkers. Cautious and Opportunistic retreat. Against three close pursuers all four fall back.
- In S07, adding a second visible pack across the escape lane changes the destination. The bot still checks the map for a walkable first step.
- In T04, swapping roster positions no longer switches which casualty gets help. Both arrangements lead to the urgent patient in reach. An accepted revive uses only the remaining channel time.
- In T06, at 79 HP, three profiles leave the nearby kit for a teammate at 11 HP. Opportunistic pursues it. An unarmed bot can now seek a visible dropped gun before it comes into pickup range.
- In E09, the bot defends the exit once the pursuers are gone. Previously, a retreat could outlast the match.

All four styles agreed on a full tactical decision in 20 of the 40 original cases, down from 26. This measure includes timers. Looking only at the action name, agreement rose from 28 to 31 cases. Some differences are in how long a bot retreats or whom it helps.

## Moving encounters

The optional `--encounters` run adds 40 short situations in [encounters.h](encounters.h). With `--out`, it writes their descriptions to `scenarios.csv` and the results to `episodes.csv`. Standard conditions use 100 seeds per profile. The other four conditions each reuse seeds 0–24 with one changed assumption. Each column uses eight equally weighted situations. The run checks 32,000 unique keys.

| Condition | Combat | Horde clearance | Looting | Teamwork | Boarding |
| --- | ---: | ---: | ---: | ---: | ---: |
| Standard | 62.3% | 90.6% | 96.9% | 61.7% | 98.1% |
| Faster Walkers | 62.3% | 26.4% | 96.9% | 45.8% | 78.0% |
| Lower accuracy | 41.9% | 91.4% | 96.9% | 53.1% | 97.5% |
| Slower survivors | 60.6% | 69.5% | 96.9% | 61.9% | 89.0% |
| Six starting rounds | 8.0% | 90.8% | 96.9% | 54.0% | 97.5% |

Combat requires the bot to survive and clear all active threats. A safe disengagement can fail that test. Horde clearance requires no damage and a final gap of at least 25 units. Looting requires the intended recipient to get the item and the bot to survive. Teamwork requires everyone standing, which is impossible in T7 because one casualty is out of reach. Boarding counts only the bot. Check `ally_out` for a companion.

In standard E4, two pursuers start about four seconds away. With 15 seconds left, the bot and its patient boarded together in 400 of 400 runs. With five seconds left (E5), the bot boarded alone in all 400. In E6 the wounded last defender boarded in 340 of 400 runs. In T4 the bot failed to save a wounded teammate from two Walkers in every run.

[The simulator](simulation.h) samples one real bot every 200 ms for 5–16 seconds. It uses scripted actors, simple movement on a flat grid, a shared shot cadence and random hit rolls, immediate weapon equipping, and simplified damage and pickups. It omits the live map, Director, human responses and full ballistics. These percentages describe the selected encounters only. They cannot predict the extraction rate in a full match.

## Replay

From the repo root, use Python 3 and a C++17 compiler. The default is `g++`. The native executable and extracted source live in a temporary directory.

```sh
python3 tests/outbreak/blackwood-decisions/run.py
python3 tests/outbreak/blackwood-decisions/run.py --out /tmp/blackwood-decisions
python3 tests/outbreak/blackwood-decisions/run.py --sanitize --out /tmp/blackwood-sanitized
cmp /tmp/blackwood-decisions/traces.csv /tmp/blackwood-sanitized/traces.csv
python3 tests/outbreak/blackwood-decisions/run.py --encounters --out /tmp/blackwood-encounters
```

The runner checks coverage and unique trial keys, compares the generated tables and full trace digest with [RESULTS.md](RESULTS.md), and fails on a difference. A match means the recorded behavior was reproduced. It does not judge whether a decision was good. Use `--out` to retain the observed report and CSV even when comparing a changed tree. The explicit `--record` option replaces the reference after review. The exact digest includes rounded movement and can depend on the compiler and math library.

## How the snapshot test works

- [run.py](run.py) builds a probe with `OUTBREAK_BROWSER_SOLO`. It takes the complete `solo::think` body and supporting functions directly from the checkout. The production headers supply squad planning, rescue, pressure, combat, navigation, factions and pacts. Source boundaries are identified by text, so edits to the headers may require updating the extraction points.
- [cases.cpp](cases.cpp) resets a focal bot in client slot 1 for each trial. The four styles share the situation, slot, site rank and seed. Production style-specific departure times and jitter remain active. Seeds 0–99 drive a local random stream. The 16,000 primary trials give each situation equal weight. The 8,000 paired controls are excluded from the personality agreement rates. These rates describe this set of situations and cannot estimate how often the behaviors occur in live rounds.
- [fixture.h](fixture.h) supplies the roster, clock, inventory state, event sinks and collision checks. Local geometry is a 35×35 grid with six-unit spacing and scripted obstacles. Other actors are placed by the scenario. There is no full map, Director spawn cycle, live physics, damage resolution or multiplayer simulation. Unused engine operations that would require more simulation abort if reached.
- Each row records the final decision at a fixed observation. I03 has five prior observations and E09 has one. I02 supplies a human gunshot and a dead Walker as cues, without attributing a kill. I05 runs the normal nearby pickup check. I08 and I10 start with a forced pact to isolate partner behavior, including for Aggressive, which ordinarily offers no pact. A firing request, revive intent, movement input or boarding decision does not establish a hit, rescue, arrival or extraction.
- [report.py](report.py) compares action, shot target and weapon, draw state, patient, revive intent, loot, prompt, partner and retreat timers per matched seed. The movement comparison adds relative goal coordinates and the horizontal movement command scaled by 100. A zero goal can mean no goal was assigned. The CSV uses `variant=0` for the primary case and `1` for its paired control. Client 0 is the human. Absent targets are recorded as `-1`. Loot IDs below `-1` identify dropped firearms. Times are in milliseconds. The prompt is a UI option for the human, separate from joining a pact.
