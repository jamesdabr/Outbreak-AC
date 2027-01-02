# Blackwood elevated pursuit

## Garage corner and bridge escapes

The follow-up adds **8 garage cases and 11 CPU decisions** to the original 59 encounters. The comparison here uses `25128a5e` as the baseline. The Clinic on Dense 421 matches the orientation of the reported Cedar Heights garage, cart and neighboring bridge. Positions are controlled reproductions. The exact foot position and infected state in the screenshot are unknown.

![The closest deck Walker now steps inside swipe range. A CPU pinned on the west rail jumps to the street.](corner-escape.svg)

### Two groups at the corner

The west rail meets the north rail near (797,189,14.4). The cart blocks the most direct route across the deck at z12. At (797,189) the nearest Walker stopped 0.054 units short of a legal swipe, while the crowd behind it obscured the collision or kept trying to return to a turn it had passed. A street Walker could also forget its last sighting before reaching the east stairs.

| Starting conditions | Previous behavior | Revised behavior |
|---|---|---|
| One Walker on deck, survivor at (797,189) | 64 detour retries, no hit in 20 s | Hit at 5.10 s |
| 24 on deck and 24 below, survivor at (797.5,189.5), (797,189) or (796.6,189.4) | No hits in 14.5 s, 9–13 stall events per run | First hit at 3.95, 4.30 and 4.15 s respectively |
| 24 on street, one initial cue at (797,189) | No hit in 42 s | Attacker took east stairs and hit at 29.25 s |
| 24 on street, sight alone at (798,190) | No hit in 42 s | Attacker took east stairs and hit at 36.40 s |
| Both groups, outside reach at (796.1,188.1) | 30 still alert at 10 s | All released by 2.45 s, no swing |
| Same overhang, move back along rail at 6 s | Hit at 6.70 s while group remained engaged | Group released, then reacquired and hit at 7.10 s |

The [movement code](../../../source/src/soloinfected.h) checks for geometry behind a queue, skips a turn only over a clear leg, and tries shorter steps along the free axis. A Walker below a high deck can investigate the last visible position for up to 30 seconds. New visible targets still take priority. After a failed approach, a [static footprint check](../../../source/src/soloclimb.h) tests for a stance within the existing swipe distance. It ignores other bodies and shares a miss for that exact position for up to 30 seconds. Movement immediately changes the lookup. These checks use geometry alone and contain no town coordinates.

Individual Walkers in a crowd can still queue or reverse. In the three mixed corner cases one follower per run triggered a stall. In the sight-only run three followers did. No one stalled twice and the first attacker never stalled. The tests retain the original support, separation, reach, windup and impact checks. An unreachable perch can still protect a survivor.

### Trapped CPUs

Six Walkers close from opposite ends of the Clinic bridge at (815,171,12) on Dense 421 and (167,207,12) on Dense 173. The [escape decision](../../../source/src/solosurvival.h) checks for a walkable way out first. For a low rail with a clear overhead path, a one-storey drop and room to land and run, the CPU turns, takes a short run-up if needed and uses the ordinary jump input. It avoids occupied landing strips and active acid pools. This is an emergency escape when several infected close in. It does not plan general jumps between rooftops.

- The previous CPUs never jumped. At either rail on both bridges they stayed pinned at 2 HP after three seconds. With the change they cleared the rail, landed on the street at 2.00 s and had 86 HP at three seconds.
- From the center, both orientations landed at 1.50 s with 100 HP. The CPU also selected the open side when only one landing zone was occupied, in both directions.
- With one open end, a lone Walker or both landing strips occupied, the CPU stayed on foot.

### Regression checks

All 59 original cases still pass. The extra steps delayed first contact by 50–200 ms on the two outer Depot positions, the timber and the crate. All other first-hit times matched. The four firing replays, 311 town traces, 154 bridge and highway traces, two online Walker checks and 24,000 native decision traces passed. In one repeat of the Pine Trail timing test with 1,536 Walkers, the median room's 95th percentile was 5.38 ms stationary and 3.46 ms moving, within the 50 ms interval. These figures cover authority ticks at Pine Trail. Rendering and other crowd placements can differ.

## Original 173 Dense investigation

**53 of 53 reachable pursuits ended in damage, up from 29.** All six no-damage controls passed. The same 59 staged encounters ran against `42a28349` and the revised engine. The two builds used identical map and route bytes, initial feet positions, cues and scripted inputs. Replaying them reproduced both summaries exactly. The sample covers the [17 surveyed locations](INVENTORY.md) on **173 Dense**. The screenshots suggest the Cedar Heights garage and Pine Trail road cut. Their exact seed, ledge coordinates and original horde state are unknown.

[Per-encounter measurements](comparison.csv) · [Scenario definitions](check.cjs) · [Room fixture](fixture.cpp)

![Measured paths on the garage and road cut. The old Walker oscillates at a nearby node. The new Walker closes on the parapet or turns west to a lower course.](paths.svg)

## What changed, in priority order

1. **Finish the approach on the correct deck.** At the Depot the Walker could see the CPU from 50 ms onward. Every new scan sent it back toward the deck node at (314,294,12) because the CPU stood 2.4 units higher. The Walker traveled 103.87 units in 20 seconds with 63 reversals. The revised [pursuit logic](../../../source/src/soloinfected.h) leaves the graph for a visible, nearby raised target when the closest landing is on the Walker's floor. A change of floor or target clears stale local turns. The bridge and Motor Works roof showed the same defect.
2. **Choose an exposed point for the swipe.** A Walker already at (311,299.9,12) could miss the center of a survivor standing over the outside of the rail. For a grounded standing survivor on raised collision geometry, the Walker can aim at the near side of the actual body within its vertical bounds. Terrain and solid hulls must leave a clear ray. Normally the Walker closes to 2.85 units. If a blocked step prevents that last approach it may start a swing at the exposed body within the existing 3.2-unit damage range. The 400 ms windup and impact check still apply. The two dodges drew swings at 50 and 100 ms and took no damage.
3. **Find a legal ascent before committing to a street node.** Aiming uphill from (98,354,0) put the Walker against an 11-unit cut. The old local straight-line test missed the lower routes. The revised [terrain search](../../../source/src/soloclimb.h) checks the footprint at half-unit intervals, including the exact endpoint. If the local search fails for a high target, it tests a turn along the bank, then longer diagonal climbs within 12 grid steps. A Walker can join a reachable part of the approach. On Pine Trail it headed west to x80, pulled up 6 units and continued over the crest. At Freight Road it climbed to 5 and then pulled 8. A visible shallow descent uses ordinary steps when the reverse grade is clear.
4. **Recover around obstacles and other Walkers.** A greedy detour behind the Depot cart favored the wrong side. A blocked final approach now searches for a position with a valid swipe, including turns that initially move away from the CPU. At a crowded bank, a neighbor can block the diagonal before a pull starts. Once per scan, a queued Walker can test the forward axes for a clear landing. Both use existing collision checks. On the 48-Walker run, seven reached z10 or higher by eight seconds and two different Walkers landed hits.
5. **Leave unreachable targets.** At (872,604,13) the isolated stack has no legal intermediate landing. Walkers dropped the cue and resumed patrol. A second visible CPU at (846,587,0) drew immediate focus and took damage at 5.20 s. The same height at y534 has a usable terrace and remains dangerous. Static terrain results, including misses, are shared by target position and floor in a match-local cache. Live actors and actual landing checks stay outside the cache.

No map edits, additional climb height, speed increases or new attacks were needed. The traces showed route selection, movement and aim failures. Ordinary collision correctly rejected the high faces and solid props.

## Outcomes

Times are seconds from placement to first damage. A timeout means no hit during the stated trial. Group outcomes use the first attacker. Reaching, striking and damaging are separate events in the traces.

| Encounter | Before | After | Observation |
|---|---:|---:|---|
| Open highway, both directions | 5.70 / 4.55 | 5.70 / 4.55 | Unchanged direct controls |
| Depot deck just inside rail | 4.35 | 4.35 | Ordinary approach |
| Depot rail, seven positions from y301.25 to y304.05 | All timed out at 20 | 5.35–6.00 | Includes the overhanging outer edge |
| Rail corner behind cart | Timeout at 20 | 7.95 | 51 blocked-step searches fell to one |
| Rail, 8 / 32 Walkers | Both timed out at 20 | 2.90 / 2.80 | Crowding compounded the old loop |
| Pine lip / inset / western start | All timed out at 20 | 10.95 / 9.90 / 5.95 | Lip also passed without a cue |
| Pine, 48 Walkers | Timeout at 20 | 5.55 | Five stall events fell to zero |
| Wounded runner, rail / Pine | Both timed out at 20 | 5.20 / 6.95 | Existing wound gait |
| Freight terrace, north / east | Timeout at 35 / 20 | 7.05 / 5.10 | No pull above eight |
| Helipad hollow descent | 18.00 | 2.45 | Travel fell from 93.58 to 12.72 |
| Stairs up / down / up-down-up | 13.10 / 11.75 / 17.25 | Same | CPU completed each route, two reacquisitions on repeated stairs |
| Bridge from below with cue | 30.20 | 30.20 | First sight at 19.65, followed the access route |
| Apex, garage stairs / Motor Works roof | 8.00 / 7.70 | Same | No Walker pull, 2 s windup |
| Clinic lip / Dairy hayloft / sawmill | Timeout at 20 / 32.40 / timeout at 35 | 6.85 / 32.40 / 24.65 | Separate locations. The sawmill required a wider turn south near y558 |

Across the 59 runs, engine stall events fell from 77 to zero. Reversals for the first staged infected fell from 1,263 to 10. None of the 29 previously successful chases took longer. Trials end on contact or timeout, so these totals cover different amounts of simulated time.

### Can the player shoot from safety?

Four additional replays use a scripted player in slot 0 with a loaded assault rifle. The player waits 12 seconds, then turns and fires through the normal camera, muzzle, spread and damage code. There is one Walker per trial. The fixed delay isolates the cost of staying put.

| Position | Old build | Revised build |
|---|---|---|
| Depot rail y303 and y303.75 | Killed Walker at 12.35 s with 100 HP at both positions | Killed Walker at 12.35 s with 30 HP at both positions |
| Pine lip y357 | Killed Walker at 12.20 s with 100 HP | Killed Walker at 12.35 s with 86 HP |
| Pine inset y359 | Chest ray blocked at 12 s. Both still at full health at 16 s | Walker came up the bank. Killed at 12.35 s with player at 72 HP |

The first three positions allowed uncontested kills. The inset also protected the Walker below. Height still buys time to shoot or reposition. A survivor screened from the Walker below a solid deck, the shelter screen, two dodges, and the isolated freight stack with one or eight Walkers are the six no-damage controls. Staging on that stack establishes a movement limit. Whether a player can reach it unassisted remains unverified.

## Validation and limits

- The [vertical suite](../blackwood-vertical/README.md) passed all 311 encounter traces across 60 lots and controls on independent seed 421 Dense. Its bridge matrix and highway checks passed another 154 traces across 13 bridge layouts and the highway. The [online Walker tests](../../online/walkers.test.cjs) passed both direct contact and sidestep cases against the rebuilt room engine.
- Each sampled infected was checked for static collision and support, with support waived mid-pull. The checks also cover vertical displacement, maximum pull, crowd separation, attack timing and the previous frame's reach at impact. Reach uses production logic. Occlusion controls, timed dodges and firing replays exercise its consequences. Ordinary steps remain limited to 1.25, pulls to 8 over 900 ms and drops to 450 ms.
- The search is bounded. A route requiring multiple terrain bends or an entry beyond 72 units can still be missed. Hidden stairs and the sawmill can require a sound cue to start pursuit. These controlled encounters do not measure how often that happens in live matches. No unresolved failure remained among the reachable cases. The tests cover Walkers and the Apex and do not establish every special infected's behavior or every generated town.

## Tick cost

| CPU on crest | Median tick before / after | 95th percentile before / after | Mean before / after |
|---|---:|---:|---:|
| Stationary | 1.386 / 1.311 ms | 4.258 / 3.864 ms | 1.710 / 1.488 ms |
| Moving | 1.757 / 1.680 ms | 5.334 / 5.013 ms | 1.976 / 1.880 ms |

Each cell gives the median of that statistic across 20 rooms per build and workload, in four batches with alternating build order. The first ten moving rooms showed a small increase in the 95th percentile (4.85 to 5.18 ms). It did not persist across the repeat. The measured cost is well inside the 50 ms tick interval. Run-to-run variation makes a speedup uncertain. Browser frame rates were outside this measurement.

These are headless authority timings on this machine, with 1,536 live Walkers confirmed at the end. The 48 near Pine Trail start with a cue. The rest start on distinct street nodes over 60 units away. The moving CPU reverses direction every 400 ms on the crest to exercise changing terrain queries. The timing excludes loading, snapshots and trace output. Each batch discards its first room and the first 20 ticks of each remaining room, then measures 140 ticks per room. The local detour budget stays at 640 cells per tick. One obstructed ledge can spend up to 480 of those cells. The static terrain search has its own bounded probes.

## Reproduce

Run from the repository root with the browser Emscripten toolchain active. The recorded run used Emscripten 7.0.0 and Node 26.13.0. Each build needs its own object cache.

```sh
suite=tests/outbreak/blackwood-pursuit
work=$(mktemp -d)
mkdir "$work/base"
git archive 42a28349 source/src source/enet tools/content web/solo web/build/client-config.json assets/manifests | tar -x -C "$work/base"
python3 -B "$suite/run.py" "$work/before" --root "$work/base" --baseline
python3 -B "$suite/run.py" "$work/after"
node "$suite/check.cjs" "$work/before" exposure baseline
node "$suite/check.cjs" "$work/after" exposure
node "$suite/check.cjs" "$work/after" check '^(pine-|rail-|crowd-)'
node "$suite/check.cjs" "$work/after" check '^(garage-|jump-)'
for version in before after after before before after after before; do
  node "$suite/check.cjs" "$work/$version" bench
  node "$suite/check.cjs" "$work/$version" bench moving
done
```

To reproduce the follow-up baseline, substitute `25128a5e` for `42a28349` and use a fresh work directory. The earlier CSV and plot cover the first 59 cases only.

The room advances in real 50 ms authority ticks. The fixture reuses the vertical harness, fixes the seed, suppresses additional Director orders, and replaces CPU strategy and shooting with fixed positions or movement inputs for pursuits. The `jump-` cases restore CPU control at placement and record the engine’s last jump time and grounded flag for three seconds. A `cue` is one call to the existing investigation logic at the initial CPU position. It supplies no future positions. Ordinary sight, memory, physics, targeting, pathfinding and combat run throughout. The Pine crowd continues through eight seconds to check followers. Other pursuit cases end at first damage or their limit. The `baseline` mode collects old behavior while still rejecting invalid setups.

Each output folder contains `summary.json` and a JSON trace per case with the initial scenario, attempts, damage, stalls and every tick. `p` and `target` use feet z. `aim` is the current steering point, which may be a graph node at support +2, body point, local detour at eye height or terrain bend. `node`, `turns`, `scan`, `retry`, `alert`, `focus`, `pull` and `swing` show route, perception and movement decisions. Actor ids in events are negative slot numbers minus one.

In the CSV, times use milliseconds and blanks mean no observation. Travel sums 3D steps. Still time counts alert ticks moving less than .001 units outside lifts and swings. Reversals require consecutive movement directions with dot product below −0.8, ignoring steps of .01 units or less. Detour probes count increases in the retry deadline. These metrics, graph-node changes and focus changes follow the first staged infected. Stall events, largest pull, first in-range sample, windup and hit cover the group. Reach samples are relative to CPU 2 and are omitted for the two-CPU trial. The dedicated firing and timing modes write `exposure.json` and `timing*.json`. Each invocation replaces its own output.
