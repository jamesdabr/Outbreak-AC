# Pursuit and sensory checks

Run from the repository root with the project's Emscripten environment active.

```sh
python3 -B tests/outbreak/blackwood-combat/study.py track --out /tmp/trial --seeds 0,1,2,3,40,41,42,43 --jobs 2
node tests/outbreak/blackwood-combat/track.cjs /tmp/trial/track 40 bus
TRACE=1 node tests/outbreak/blackwood-combat/track.cjs /tmp/trial/track 0 stalker-hidden
```

Each row is a fresh 50 ms authority on the fixed checkpoint. The seed varies the starting lane by up to 0.7 units and controls idle randomness. Local inputs drive the survivors, fire one upward shot in noise cases and leave movement, hearing, detection, attacks, collision and routing live. New Director orders are suppressed and the Stalker's deployment cue is cleared to isolate unprompted selection. Observations end at the first focal damage or the case cutoff. A missing hit can mean time ran out. The short Stalker cases test choice only.

## Baseline across 240 trials

| Question | Result in eight inputs per case |
|---|---|
| Can an unseen squadmate change a Stalker's choice? | In `stalker-alone`, A at 18 units beat B at 28 every time. Adding A's teammate behind the school wall changed all eight first choices to B, exactly as a visible teammate did. The Walker still chose A in all eight. |
| Does a teammate outside detection range count? | In `stalker-far`, A at 52 beat B at 60 every time. Adding a teammate at 71, beyond Stalker range 68, flipped all eight to B. |
| Does a Walker require a facing angle or line of sight? | Front and rear at 20 both acquired at 50 ms and hit at 3.75 s. All acquired at 47, none at 50 in the first 500 ms. The ordinary scan is radial. The silent school wall prevented acquisition throughout. |
| Do shots grant a lock? | All heard the shot behind the school wall from an initial gap of 35. None acquired the unseen shooter. None heard it from an initial 45. Idle movement precedes the shot. |
| Can targets enter, leave, hide or switch? | Approaching from 54 produced a median first lock at 550 ms. Fleeing broke lock at 1.3 s and avoided damage through 12 s. All eight switched when the first survivor passed the second in priority. The corner broke lock at 1.05 s in median and all eight later took a hit. |
| Do alternate routes work? | The freight doorway took 4.55 s to hit versus median 7.325 s in the obstructed, noisy approach. All eight found the low-wall and crate detours. Median horizontal gap closed per unit traveled was 0.685 and 0.52 respectively. On the two-sided rail obstacle all acquired and five hit within 9 s. No production stall events were emitted. |
| Can Walkers intercept, surround or climb? | The wave Walker led the crossing for 1.4 s and hit at 2.5 s versus 4.05 s for a normal Walker. Wave status also changes speed and range. The four-sided pack measures sectors within 12 units while the target moves. The rail roof removed immediate melee access until a climb and survivor movement brought them together. Hits landed at 4.95 s. |

The baseline Stalker applied a 14-unit isolation penalty from a squadmate inside 24 units even without a sensory check on that squadmate. The [combined rerun](RESULTS.md#infected-perception-and-escape) restricts the penalty to visible, in-range allies and retains the visible-ally preference. Radial Walker sight and time-limited sound investigation are separate design choices.

## Movement examples

| Case and elapsed time | Actor position | Target or steering decision |
|---|---|---|
| School bus, seed 40, start | 406.78,302 | Survivor stationary at 406.78,280 behind bus |
| 1.05 s | 408.53,303.81 | Hears shot and remembers location without a lock |
| 4 s | 402.46,300.01 | Follows node 3148 toward 398,300 |
| 8 s | 386.07,295.33 | Turns north toward node 3588 at 386,294 |
| 8.05 s | 386.12,295.44 | Seven-second memory expires before sight returns |
| 12 s | 389.36,304.35 | Wandering, still no lock |
| School corner, seed 0, 1.05 s | 439.58,258.61 | Loses sight. Last seen x is 433.19 while actual x is 429.37 |
| 2 s | 438.23,253.85 | Still pursuing x 433.19 while survivor has moved to 428.17 |
| 4 s | 436.01,243.76 | Sight restored. Follows a short detour to the newly observed position |

The bus produced four acquisitions, one attempted strike and no damage by 12 s. A long detour can outlast a sound. This does not establish a pathfinding fault or warrant more memory.

In `track.jsonl`, each trace sample contains elapsed milliseconds, actor x/y, survivor 0 x/y, geometric sight bit mask, focus ID, remembered x/y, steering x/y, route node, detour corners remaining, stall flag and actor and survivor foot heights. Sight excludes the range test. A focus of −1 means no lock. Gap and travel statistics use horizontal coordinates. `detectGap` uses the prior tick positions. `reached` requires sight and a gap within three units with less than two units of height difference. Traces sample every 500 ms and at transitions, or every tick with `TRACE=1`.
