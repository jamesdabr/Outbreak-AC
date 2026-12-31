# Blackwood extraction pressure tests

## Motor Works to Rail Yard in the main game

[Results](MOTOR_WORKS.md) · [All 81 encounters](motor-works.csv)

Run `python3 -B tests/outbreak/blackwood-density/run.py --out /tmp/motor-works --town 173 --seeds 3` with the browser toolchain active. Use a fresh output directory for each study. The three map densities use the same Blackwood generator as the game. Each squad starts on one of three lanes at the motor pool with the same kit. The scenario starts with two minutes remaining, fixes the destination at Rail Yard and gives the initial crowd a sound cue at the exit. Shared ground nodes and shuffled prefixes keep starting Walker positions matched. The Director can add the Apex. The trial suppresses other reinforcements.

All 81 rooms recorded an entrant and an Apex. On Dense, reducing the starting crowd from 72 to 36 lowered average visible pursuers from 0.69 to 0.26 and raised escapes from 20 to 34 of 72 starters. At 72 Walkers, 48 movement warnings occurred across 27 rooms, including repeated warnings from the same infected. At 36 there were three warnings and at 12 there were none. This small sample covers one route and one map seed. It gives no basis for a map-wide population cut.

In the CSV, `blocked_pct` records mapped building footprint as a percentage of the full map and `peak_gate_walkers` counts Walkers near Rail Yard. The older Highway Gate study below uses local solid coverage and a separate test map.

## Isolated Highway Gate experiment

[Results by layout](RESULTS.md) · [One row per match](rooms.csv) · [CPU perception](../../../source/src/solodecisions.h) · [Director](../../../apps/player/director.js)

These tests ask whether more cover around Highway Gate helps survivors reach the site, complete the defense and board. They run the final two minutes of Squads in the embedded Blackwood engine, with CPU survivors and no renderer or network. The maps and staging functions exist only in the test build.

## What happened in the recorded runs

The clearest comparison is one four-person squad. It has enough seats for everyone and no rival squad.

- **Crowd size mattered.** Across three layouts and 12 seeds, 144 of 144 starters escaped with zero Walkers, 143 with 12, 46 with 36 and one with 72.
- **Reaching the site and holding it were different problems.** Against 36 Walkers, at least one CPU reached the defense area in all 36 matches. Boarding opened in 10 of 12 open matches, 9 of 12 with blocks and 5 of 12 dense matches. The share of standing samples with five or more visible pursuers fell from 34.8% to 18.7% between open and dense. Cover also breaks sightlines, so this measure can fall while infected are still close behind walls.
- **More starters changed the fight.** Against 72 Walkers, someone escaped in 1 of 36 matches with four survivors, 8 of 36 with eight and 28 of 36 with twelve. Extra squads also shoot at each other and compete for seats. Even with zero Walkers, only 98 of 288 starters escaped with eight CPUs and 75 of 432 with twelve.
- **The Apex appeared in 421 of 422 matches with an entrant.** In the exception (blocks, seed 9, four CPUs, 72 Walkers), one defender entered at 10.45 s and went down at 12.20 s. The director had no safe Apex site during that interval. The squad was eliminated at 13.35 s. In ten other matches nobody entered.

These are short, matched encounters on one family of street layouts. The 12 seeds per case rotate approach lanes and vary the starting crowd. They do not generate 12 different cities. Survivors in a match share the same fight, so count matches as the independent trials. A timed pickup, a full round with ongoing reinforcements and human play would each need a separate comparison.

## Setup

| Variable | Cases | What stays fixed |
| --- | --- | --- |
| Ground blocked by cover | Open 5.40%, blocks 16.17%, dense 26.93% | Same 144 × 144 area, six building footprints, two through-passages and two crates |
| CPU survivors | 4, 8, 12 | Four per squad, 100 HP, 50 armour, pistol and assault rifle. Squads start in separate lanes |
| Walkers at the start | 0, 12, 36, 72 | Same shuffled list of legal positions for each seed. Smaller crowds use the first positions in that list |
| Extraction | Highway Gate | Current 60-second defense, boarding rules, Apex placement checks and 4, 6 or 8 seats respectively |

[build.py](build.py) replaces the same patch of Blackwood in each test map. Only the building widths change, from 12 to 30 to 48 world units. Coverage counts raised ground cells including the crates, excluding the passages. The normal map route checks run for each variant. Every starting pad and the gate must be on the connected route network. Walker origins come from the intersection of all three networks, at least 12 units from the gate.

[fixture.cpp](fixture.cpp) stages the squads south of the exit. Each seed rotates the first squad's lane and preserves assignments across layouts and crowd sizes. Walkers start investigating a single noise at the gate. They choose targets through normal AI. [encounter.cjs](encounter.cjs) permits only the director's Apex orders, so extra waves, redirects and other predators cannot change the starting-load comparison. Combat, conversion to Crawlers, retirement, pathfinding, revives and rival fire continue normally. Each match runs in a fresh process in 50 ms steps until the engine reports a result.

## Reading the measurements

- `first_entry_ms`, `apex_ms` and `board_ms` are elapsed milliseconds since staging. An empty field means the event never occurred. `entrants` counts distinct survivors who entered the defense area. `escaped` counts survivors who boarded.
- Every 250 ms each standing CPU contributes one observation to `standing_samples`. `visible_sum` counts visible infected within 25 units across those observations. `chasing_sum` counts the subset focused on that CPU. Both include the Apex. `peak_chasing` is the largest such count for one CPU at one observation. `swarmed_samples` counts observations with at least five focused pursuers. The report gives every match equal weight, including early wipes.
- `peak_gate_walkers` is the largest sampled number of live Walkers and Crawlers within 32 horizontal units of the gate, regardless of focus or visibility. `walker_kills` includes converted Crawlers. `stalls` counts movement stall events.
- `infected_hp` and `survivor_hp` count HP **lost by survivors** to each source, including damage while downed. Survivor damage can include friendly fire. `infected_downs` counts downs caused by infected.

## Reproduce

From the repository root, activate the browser build toolchain. The recorded runs used the game at `67f177b5`, Emscripten 7.0.0, Node 26.13.0 and Python 3.12.3.

```sh
lab=tests/outbreak/blackwood-density
out=$(mktemp -d)
python3 -B "$lab/run.py" --out "$out" --replays
diff -u "$lab/rooms.csv" "$out/rooms.csv"
diff -u "$lab/RESULTS.md" "$out/RESULTS.md"
```

The default runs 432 matches plus one independent repeat to check determinism. For a shorter run use `--seeds 3` to exercise all 36 combinations and all three starting lanes in 108 matches. Seed counts must be positive multiples of three. Use `--jobs 2` to limit parallel match processes. The optional `--replays` flag records positions every half second and at match end for seed zero in each combination, under `$out/replays`.

To validate the saved matrix and regenerate the report with Python alone, run the following from the repository root.

```sh
lab=tests/outbreak/blackwood-density
python3 -B "$lab/report.py" "$lab/rooms.csv" | diff -u "$lab/RESULTS.md" -
```
