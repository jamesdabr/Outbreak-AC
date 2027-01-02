# Blackwood combat experiments

[Findings, changes and open risks](RESULTS.md) · [CPU vs infected](engage.md) · [PvP](pvp.md) · [Pursuit](track.md) · [Initial Walker speed](running.md)

Five focused probes use the [existing room runner](../blackwood-gameplay/run.py), the embedded Squads server, Blackwood Checkpoint geometry, the game’s physics and the [Director](../../../apps/player/director.js). Each trial creates a new authority. Authority ticks are 50 ms of game time. Small encounters suppress unrelated orders and stage only the relevant actors. Full rooms run with normal orders across generated towns. The earlier [native decision checks](../blackwood-decisions/README.md) supplement these runs with simplified movement and injury resolution.

## Reproduce from the project root

Use the project's Emscripten environment, Node and Python 3. The first build also needs the usual Emscripten ports. Run once per revision, with separate outputs and object caches. Use the same fixtures on both builds. The evidence bundle includes the prior gameplay patch against `10ed582b` and the subsequent production changes separately. An unmodified checkout of that commit predates both sets of changes.

```sh
lab=tests/outbreak/blackwood-combat
game=tests/outbreak/blackwood-gameplay
out=/tmp/combat-after
short=0,1,2,3,40,41,42,43
long=0,1,2,3,4,5,40,41,42,43,44,45
for suite in engage pvp track
do
    python3 -B "$lab/study.py" "$suite" --out "$out" --seeds "$short" --jobs 2
done
for suite in opening finale
do
    python3 -B "$lab/study.py" "$suite" --out "$out" --seeds "$long" --jobs 2
done
node "$lab/engage.cjs" "$out/engage" "$(seq -s, 4 35)" compass > "$out/axes.jsonl"
RUNNERS=1 node "$lab/engage.cjs" "$out/engage" "$short" > "$out/runners.jsonl"
for axis in ew ns
do
    PVP_OPENING=1 node "$lab/pvp.cjs" "$out/pvp" "$(seq -s, 0 31)" "shotgun-$axis"
done > "$out/axis.jsonl"
python3 -B "$game/run.py" downed --out "$out" --seeds "$long,46,47" --jobs 2
python3 -B "$game/run.py" match --matrix --out "$out" --jobs 4
```

Use `--case` with one suite for a shorter check. For example, `python3 -B "$lab/study.py" finale --out "$out" --case logged --seeds 44` starts at the defense and runs all six configurations. Use a different output folder to preserve the larger batch. Compare the two directories or the archived `before` and `after` JSONL files.

```sh
a=/tmp/combat-before
b=/tmp/combat-after
python3 "$lab/compare.py" "$a" "$b"
python3 "$lab/finale-report.py" "$a/finale.jsonl" "$b/finale.jsonl"
python3 "$lab/finale-report.py" "$a/finale.jsonl" "$b/finale.jsonl" --min-seed 40
python3 "$game/compare.py" "$a/match.jsonl" "$b/match.jsonl"
python3 "$game/focused.py" "$a/downed.jsonl" "$b/downed.jsonl"
python3 -B tests/outbreak/blackwood-decisions/run.py --encounters --coordination
```

The combat comparison checks matching inputs and reports the three targeted contrasts. The finale report checks for the same roster, equipment, starting positions, population, seats and Predator placements. `--case` also works on that report. Use `TRACE=1` with the direct Node pursuit command for a sample every tick. The featured paths come from `bus` seed 40 and `corner` seed 0. [Trace format and observations](track.md).

## What varies

- The first four or six seeds and the second group starting at 40 are separate batches. Compass and first-shell checks have their own seed lists. A seed fixes the starting experiment. Later movement, collision and random draws can diverge. Repeated actors and rotations are paired observations.
- The fixed crowd experiments use a second seed stream for a nested subset of Walker slots. The live opening uses one draw per accepted Walker. The fixture adds a timer tied to the spawn generation in a private copy of the gait function. The timer permits a six-second pursuit burst. It grants no target, wave membership, hearing, lock, alert or navigation benefit. Production already runs on wounds, alarms and waves, so the extra 0% arm is the control.
- The finale starts at 10 minutes at Highway Gate. It uses health, armor and selected weapons sampled at 8:00–8:51 from the supplied round. The timing, checkpoint pads, approaches, available loot and squad histories are controlled approximations. The log cannot reconstruct player input, exact coordinates or a second weapon. The approach rotates by seed. Everyone can move from the first tick.
- `logged` starts three squads of four with 20 Walkers and eight seats. `staggered` puts one squad inside, one approaching and one farther out with 40 Walkers. `two-squads` and `late-pressure` use eight survivors and six seats with 20 and 40 Walkers respectively. `last-push` has two pairs, three seats, 20 Walkers and 20 seconds of defense remaining. The engine resolves boarding and the round deadline. The staggered comparisons vary crowd size as well as distance.
- A non-Apex Predator is one Stalker, Screamer or Brute rotated by seed. It enters through the live deployment checks as an existing threat. The fixture supplies it deliberately, so spawn frequency is outside this experiment. For the Apex the fixture accepts only actual Director orders. It leaves the exit, defender, capacity, route, collision, sight and headroom tests in force. Other reinforcements are suppressed. The [Director](../../../apps/player/director.js) reserves one of three Predator slots for the once-per-round Apex. The [engine](../../../source/src/soloinfected.h) enforces the species limits and applies the slam, displacement, rally and rampage.
- Each finale row includes a five-second timeline with living, downed and inside counts, defense time and standing coordinates. Occupancy and cross-squad contest time use events up to boarding. The survivor averages condition on rooms still defending. A rapid loss is four deaths within five seconds, not necessarily an entire team. Wipe events count separately. A down may be caused by a rival and resolved by a squad wipe when the last standing member falls.
- Use `--seeds "$(seq -s, 60 83)"` for the extra finale check. Compare only `variant == "both"`. The evidence retains this arm alone. For the added rescue check use `downed --case lone-guard` with seeds 60–107. Serial performance comparisons reuse the complete-room builds, alternating their order across seeds 75, 78, 0 and 11. The workload changes along with gameplay.
