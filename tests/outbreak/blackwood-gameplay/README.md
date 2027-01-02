# Blackwood gameplay experiments

Use one case to investigate a decision, then compare matched inputs in complete rooms. [The first study](RESULTS.md) covers the gameplay changes, limits and follow-up questions. No browser, rendering, listening socket, installed game or live players are required.

## Running from the repository root

Use Python 3, a C++17 compiler and the project's browser build prerequisites for the WebAssembly cases (Emscripten, its usual ports and Node). Activate the same emsdk environment for both builds. Keep outputs outside the source tree. On this machine the native compiler is GCC and the JavaScript runtime is Node 26.

```sh
lab=tests/outbreak/blackwood-gameplay
out=/tmp/blackwood-after
python3 -B "$lab/run.py" rescue --case last_chance --seeds 0,1,2 --out "$out"
python3 -B "$lab/run.py" downed --case lone-guard --seeds 0,1,2 --out "$out"
python3 -B "$lab/run.py" loot --seeds 0,1,2,40,41,42,43 --jobs 3 --out "$out"
python3 -B "$lab/run.py" match --town 421 --density mixed --seeds 78 --out "$out"
python3 -B "$lab/run.py" match --matrix --jobs 3 --out "$out"
```

Each command replaces only the requested suite's JSONL results. A single case replaces the suite file too. Use separate directories for revisions and use the same harness in both. For a quick batch, use `all --seeds 0,1 --jobs 2`. For the study's complete inputs run the following once per revision.

```sh
python3 -B "$lab/run.py" cohesion --seeds 0,1,2,3,4,5,6,7,40,41,42,43,44,45,46,47 --out "$out"
python3 -B "$lab/run.py" rescue --seeds "$(seq -s, 0 47)" --out "$out"
python3 -B "$lab/run.py" downed --seeds 0,1,2,3,4,5,40,41,42,43,44,45,46,47 --jobs 3 --out "$out"
for suite in loot specials pacing
do
  python3 -B "$lab/run.py" "$suite" --seeds 0,1,2,3,40,41,42,43 --jobs 3 --out "$out"
done
python3 -B "$lab/run.py" match --matrix --jobs 3 --out "$out"
python3 -B "$lab/run.py" match --openings --jobs 3 --out "$out"
before=/tmp/blackwood-before
for suite in cohesion rescue downed loot specials pacing
do
  python3 -B "$lab/focused.py" "$before/$suite.jsonl" "$out/$suite.jsonl"
done
python3 -B "$lab/compare.py" "$before/match.jsonl" "$out/match.jsonl"
python3 -B "$lab/compare.py" "$before/openings.jsonl" "$out/openings.jsonl"
```

To reproduce the original comparison from a checkout of `10ed582b`, copy this directory plus the updated `blackwood-decisions/{build_cases.py,cases.cpp,run.py}` into the same relative paths in that checkout. Keep that checkout's game sources. The shared builder extracts complete production functions at named boundaries. It fails if they drift. No changes to the map generator or the density study are needed. Use fresh output and object directories for each checkout. `--cache` can reuse objects within a revision. Avoid simultaneous builds writing to the same cache.

## Choosing a case

| Suite | Case names and adjustable inputs | What the results mean |
|---|---|---|
| `cohesion` | `quiet`, `small`, `horde`, `obstacle`, `split`, `lost`, `clear`, `human`, `door`, `return` in [cohesion.cpp](cohesion.cpp) | Four profiles, 24 seconds. A split starts above 42 units and recovers below 28 with the same leader. `abandoned` counts members still separated following a retreat at cutoff. Blocked steps and direction reversals are navigation diagnostics. Leader loss is scripted. Human cases use representative movement. |
| `rescue` | `quiet`, `doorway`, `choice`, `combat`, `guard`, `retry`, `surrounded`, `last_chance`, `too_close` in [rescue.cpp](rescue.cpp) | Four profiles. First coordination check in range, assignment, approach, intent, server acceptance and completion. Negative times indicate missing stages. Veto reasons are inferred from decision state. Ends at resolution or bleed deadline. |
| `downed` | [downed.cjs](downed.cjs) includes `quiet`, `bleed`, `two-down`, `wipe`, `rifle-open`, `rifle-cover`, `one-far`, `two-far`, `six-healthy`, `six-staggered`, `lone-guard` and `four-` or `six-` with `far`, `near`, `crawl`, `aid`, `guard` | Time from down, actual damage, pending attacks, causes, longest uninterrupted physical aid opportunity, accepted hold and guard damage. An opportunity is an upper bound. Scripted aid starts after 250 ms except for the immediate lone-guard control. Unresolved cases are censored. |
| `loot` | [loot.cjs](loot.cjs) defines `near`, `sparse`, `pressure`, `interrupted`, `escape`, `surrounded`, `depleted`, `dry`, `swap`, `mixed-drops`, `competition`, `shared-drop`, `crate`, `blocked` | Real redeployment, then controlled placements. Per-player live inventory, time dry until success/death/cutoff, traveled distance, selections, skipped items, swaps and missed pickups. A death while unarmed does not establish that scarcity caused it. |
| `specials` | [specials.cjs](specials.cjs) combines each lowercase species name with `-still`, `-moving`, `-retreat`, `-crate`, `-squad`, `-mixed`. Also `brute-sidestep`, `brute-crate-retreat`, `screamer-reserve`, `apex-reserve`, `none-reserve`, `none-mixed`, `none-squad` | Attempts, hit or hold, first impact, restraint, displacement, formation spread, shots, acid and indirect Walker pressure. Redirects may include the same actor repeatedly. `TRACE=1` adds detail for specials and downed. |
| `pacing` | [pacing.cjs](pacing.cjs) defines `opening`, `unopposed`, `contest`, `crowded`, `light`, `medium`, `heavy`, `single`, `split`, `full`, `apex`, `waves` | A live 90-second opening or staged last two minutes at Highway Gate. Squad slots, approaches, crowd, deaths, wipes, downs, entry, occupancy and seats. Fixed crowds suppress new orders. The Apex case allows the normal Apex order. Waves retain the Director. |
| `match` | [run.py](run.py) defines four development inputs and twelve validation inputs. `--matrix` uses these instead of the single town and seed options. | Full generated towns, four Squads and all normal systems through a terminal result. Two initial local slots hand control to the CPU after initialization. Human input, real networking and rendering are outside this test. |

## Reading the measurements

The two native suites extend the existing [decision lab](../blackwood-decisions/README.md). They use the live decision tree on 200 ms steps, simplified movement, visibility, combat and Walker pursuit. The rescue case also runs the server's arbitration and completion logic. Neither estimates match success rates. The other suites use the embedded server, actual collision, game ticks of 50 ms and the JavaScript Director. Focused setups suppress unrelated population orders. Each trial starts a new authority. Use the case declarations for parameter changes and keep any controls matched.

Full rooms run in separate Node processes. Use `--openings` for the same map mix twice with fresh seeds 81–112, stopping at 60 seconds. Set `TRACE=1` for a full room to retain chronological decisions and life events. Exclude traces from timings. The seed fixes the clock origin and Director roll stream. Link inputs matter, so match runs always get a dedicated binary in `room/`. Different decisions can change subsequent random draws. Compare distributions over rooms. The independent unit is a room, not a frame or an individual follower sample.

- `fixed` samples available followers once a second. `formation` counts integer distances when the game emits formation telemetry. The two denominators differ. Splits count same-leader crossings on adjacent seconds before extraction.
- `near` and `withinReach` use same-tick post-update positions and standing teammates. A same-tick finish can remove the position. Neither radius guarantees visibility, safety or a valid route. `channels` counts accepted holds visible after the tick.
- `rearmed` includes only observed first-loaded events after a return. Always report the denominator of all returns. `teamDamage` uses original team membership. Damage events can include multi-victim attacks and repeated acid ticks.
- Snapshot counts are standing, downed, waiting and extracted. Eliminated slots are omitted. The eight-minute sample follows the tick at the exit boundary. Exit deaths include that tick. Early terminal clock jumps are excluded from elapsed time.
- `ticks` times the headless update, including event callbacks. `spawn` selects updates offering at least one spawn site. Think deadline changes and changed route goals approximate work and exclude repeated searches for the same goal. Use serial, alternating matched runs for timing. Headless timings cannot establish browser FPS.
