# Extraction under pressure

Each seed plays 101 fresh Blackwood Squads rooms using the [embedded match authority](../../../source/src/matchauthority.h) at 50 ms per tick. The [fixture](deadline.cpp) reuses the [previous endgame setup](../blackwood-combat/finale.cpp) and its sampled health, armor, selected guns and reserves. Teams rotate across the four approaches to Highway Gate. All actors can move and fight from the first tick. Each position must pass a collision check. The fixture selects the initial conditions and lets production rules resolve combat, aid, wipes, the seat offer and extraction.

## Reproduce

Activate the project's Emscripten environment. Use separate output folders for each revision. The report accepts a single run, two matched files, `--case outside` for one layout, or `--min-seed 40` for the second seed group.

```sh
python3 -B tests/outbreak/blackwood-combat/study.py deadline --out /tmp/windows-before --seeds 0,1,2,3,40,41,42,43 --jobs 3
python3 -B tests/outbreak/blackwood-tactics/deadline-report.py /tmp/windows-before/deadline.jsonl /tmp/windows-after/deadline.jsonl
```

## Time and conditions

The longest legal defense is 60 seconds. All 16 main cases use a projected 9:00 opening. The 90-second checkpoint begins at 7:30 with 30 seconds of ordinary play before the reveal. It allows the normal pre-exit redeployments and has different information available. The 60, 30, 15 and 5-second checkpoints start with the corresponding amount left on a continuously occupied defense. Open boarding begins with the last 50 ms of defense processed by the server before the first CPU choice. It permits existing threats to be admitted during defense. The shared opening is an earliest time. If nobody stays inside the 32-unit ring the actual opening can slip or never occur. Entry within four units automatically claims an available seat once open.

| Cases | Comparison |
|---|---|
| `clear`, `patrol`, `horde`, `dry` | One defending squad with zero, five or thirty Walkers. The five are a subset of the thirty. The dry case gives each firearm two rounds and no reserve against the same thirty. |
| `contest`, `crossfire`, `runners` | Two squads enter a contest with zero or twenty Walkers. In the runner variant, the first PvP aim enables the [six-second pursuit experiment](../blackwood-combat/running.h) on up to three surviving Walkers. It grants no target, sight or hearing. A fight that ends without a PvP aim gets no burst. |
| `predator`, `apex`, `both` | Keep the crossfire roster, crowd and starting geometry. Add one Stalker, Screamer or Brute chosen by seed, enable the Director's Apex order, or do both. |
| `late`, `three`, `approaches` | One squad starts well outside a two-squad contest. Three squads contest the ring from three sides. In the three-approach case only the first member has reached the rim, with eleven still at least 70 units away. All use twenty Walkers. To avoid placing them on changed survivor pads, some origin nodes differ between these layouts. |
| `inside`, `outside`, `apex-aid` | The same defender starts down through server damage inside the ring, 36–47 units from its center, or inside with the Apex enabled. Actual contact can come after a revive. |
| `last-aid` | Repeat the outside rescue with one second between projected boarding and the end of the round. This separate control uses the five windows from 60 seconds through open boarding. There is no pre-reveal phase at this point. |

Ordinary reinforcements and roaming orders are suppressed to keep the initial crowd fixed. Real Walker movement, hearing, pursuit, combat, retirement and pressure changes continue. A non-Apex Predator uses the engine's deployment checks at an eligible hidden route. The single Apex requires a real Director order with a standing defender, visibility checks, route and clearance. A deployment does not guarantee an attack or simultaneous contact. For each room the recording includes the actual special admissions, damage by source, team composition, gun counters, Walker nodes and each extra run window. The old and new executions can diverge after the first changed decision.

## Reading the report

- **Seats** counts extracted survivors over the locked offer. **Squads** counts teams with at least one standing or extracted member at resolution. **Aid** counts every completed revive, including repeat downs. The patient summaries separately test the initially downed survivor.
- **Miss** counts a standing defender in the ring at opening who remained standing when time ran out with empty seats. The raw `missed` array also includes competitors killed or denied by a full exit. **Loss** counts squads with at least three deaths within five seconds. Death causes describe the finish, which can differ from the original wound.
- **Return** counts unique standing defenders who came back after leaving the ring over all who left before boarding. It measures movement regardless of tactical intent. **Ring s** averages time with at least two squads present together before boarding. **Late** counts delayed openings. **Lag s** averages the extra wait across openings, including on-time openings. Rooms that never opened are reported separately.
- **Long non-return aims** counts pre-boarding firearm decisions beyond 13 units against someone who had not recently hit the shooter. These are candidates for review. A squad grudge or a seat shortage can still justify a shot. Sight breaks require a blocked sightline to a previously visible rival still within 49 units and no remaining visible rival. Either actor can cause the change.
- `changes` records elapsed milliseconds, actor, action, visible infected within 25, pursuers, closest visible distance, ammo and leader gap. `route` samples changed actions, roles and destinations every 500 ms with actor, position, goal, defense remaining, patient, cover assignment and visible rival mask. Early-return actions can retain the preceding goal. `stances` records team, rival team, [decision reason](../../../source/src/solorelations.h) and distance. `rescues` records helper, patient and assignment, interruption or guard as 0, 1 or 2. Each array starts with elapsed milliseconds. These are observation-only hooks on the test room.
- Seeds and starting cases are paired. The same map, rotations, actor slots and repeated layouts limit generalization. A 90-second start can include a redeployment or an early wipe before the seat offer. Count that window separately when comparing time pressure in the revealed phase.
