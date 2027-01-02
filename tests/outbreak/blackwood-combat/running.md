# Initial Walker pursuit speed

**Keep the current 0% extra runners.** An individual runner caught a stationary target sooner. The fixed crowd experiments changed the cost of disengaging and some PvP outcomes. In live openings neither increase reliably raised encounter frequency or damage. The 15% treatment needs particular scrutiny during a firefight. The sample is too small to estimate how often these fights will occur in human play.

These are baseline experiments on the working tree at the start of the combat study, including the preceding squad and rescue fixes. See the main study for the combined changes and staged extraction results.

## What changes

Production has no independent initial runner roll. Wounds, alarms and wave orders already change speed. The [test-only overlay](study.py) enables the existing 8.32 unit/s pursuit gait for six seconds from placement, using the alarm duration. A healthy ordinary Walker otherwise pursues at 5.2 units/s. Squads wave orders still take precedence at 9.36, and severe wounds at 10.4. The overlay keys the timer to a slot and generation. It leaves idle wandering, hearing, sight, memory, targets, damage and wave state alone. Giving a Walker an alarm or wave flag directly would confound the comparison.

For each percentage there are 40 staged encounters over eight seeds, 12 staged firefights and 12 live openings. In each fixed 20-Walker crowd a separate seeded permutation selects zero, two or three individuals. Both faster individuals in the 10% run are also among the three in the 15% run. The live opening draws once per accepted Walker, independently of game random draws. Some are already in waves. Later orders can change after a different encounter, so the live comparison includes Director feedback.

## Results per treatment

| Fixed pressure, 40 encounters and 64 CPU lives | 0% | 10% | 15% |
|---|---:|---:|---:|
| Rooms with infected damage | 8 | 8 | 8 |
| Total infected HP dealt to survivors | 800 | 800 | 800 |
| CPU deaths, all in the encirclement | 8 | 8 | 8 |
| Firearm rounds | 218 | 234 | 228 |
| Infected killed | 43 | 49 | 51 |
| Broke contact / CPUs entering fallback | 41/64 | 40/63 | 38/62 |
| Close frontal retreat, breaks / CPU lives | 7/8 | 5/8 | 5/8 |
| Rifle pickups on escape lane / eligible lives | 8/8 | 8/8 | 8/8 |
| Any standing pair beyond 42 in four-CPU trials / 96 s | 22.25 s | 16.60 s | 6.50 s |

All eight encirclements per treatment resulted in a death, with median first damage at 0.80, 0.775 and 0.80 seconds. No other fixed solo or single-squad scene took damage during 12 seconds. The pickup median was 0.8 seconds throughout. A break requires three seconds clear after fallback and may be followed by another fight. The denominator varies because a CPU can avoid fallback entirely. See the [encounter definitions](engage.md).

| Fixed 2v2 crossfire with 20 Walkers, 12 rooms of 20 s | 0% | 10% | 15% |
|---|---:|---:|---:|
| Rooms with infected damage | 2 | 3 | 3 |
| Rooms with rival damage | 9 | 10 | 11 |
| HP lost to infected / rivals | 126 / 440 | 114 / 684 | 320 / 960 |
| Downs / deaths | 0 / 0 | 2 / 2 | 5 / 4 |
| CPU slots standing at the cutoff | 48/48 | 46/48 | 43/48 |
| Rounds fired | 573 | 581 | 635 |

One seed (43) accounted for two of the four deaths at 15%. Five downs in three affected rooms warrant a human test of escape routes while returning fire. These are all-cause deaths. Movement can expose a CPU to a different rival, and a changed decision can advance the random stream differently.

| Live first minute, 12 checkpoint rooms and 192 starting slots | 0% | 10% | 15% |
|---|---:|---:|---:|
| Selected / accepted Walker spawns | 0/6,944 | 691/6,774 | 1,038/6,928 |
| Rooms with an infected hit | 12/12 | 11/12 | 12/12 |
| Median first infected hit among those rooms | 22.98 s | 22.75 s | 21.88 s |
| Infected damage episodes / hits | 41 / 340 | 28 / 289 | 38 / 312 |
| HP lost to infected | 4,282 | 3,600 | 3,904 |
| Rounds fired | 4,237 | 4,077 | 4,056 |
| Loaded by 15 s | 189/192 | 189/192 | 189/192 |
| Distant follower samples / total | 1,316/2,904 | 1,272/3,073 | 1,215/2,985 |
| Deaths / squad wipes | 27 / 0 | 23 / 0 | 24 / 0 |
| Standing at 60 s including returns | 178/192 | 184/192 | 184/192 |

An episode starts with a survivor's first infected damage or a new hit after 15 seconds clear. Deaths allow returns. At 10% the first hit came earlier in five rooms and later in six, with one censored. At 15% it came earlier in seven and later in five. Infected HP loss rose in six rooms and fell in six at 10%. The aggregate drop does not establish a protective effect.

## Sensory and timing checks

A separate movement check followed the same Walker with the timer disabled and enabled in five scenes for seeds 0, 60 and 61. At 20 units on an open lane all three pairs moved 5.20 and 8.32 units in the first second and first hit at 3.75 and 2.55 seconds. At 47 units, first hits came at 8.95 and 5.80 seconds. Silent movement traces matched in every pair with a survivor outside sight range (50 units for 0.5 s) or behind the school wall (35 units for 3 s). In a second school case a shot at 1.05 seconds produced a faster search without a hit during the trial. The traces record positions and actions. They cannot independently verify every internal sensory state.

Six serial seed batches rotated the order of the three configurations. Replays of seeds 0, 1 and 2 reproduced all 18 non-timing records. Fresh seeds 60–62 had zero firefight deaths in every configuration. Their live openings had 10, 13 and 8 deaths respectively. The direction of the 10% difference reversed on these fresh inputs. There is no dependable increase in pressure across these contexts.

| Headless authority cost, serial batches | 0% | 10% | 15% |
|---|---:|---:|---:|
| Mean update, fixed 2v2, 2,400 ticks per treatment | 1.203 ms | 0.996 ms | 1.118 ms |
| Mean update, openings, 7,194 ticks per treatment | 2.551 ms | 2.386 ms | 2.550 ms |
| Updates over 50 ms, fixed / opening | 1 / 0 | 0 / 0 | 0 / 0 |

This measures the authority update including Director and event callbacks. JIT warmup, background work on the host and varying game workloads affect the numbers. All treatments use the same instrumented binary. They cannot establish a performance improvement, the overhead of adding a switch to the game, or a browser frame rate.

## Reproduction

Use the same game revision for all three arms. From the project root with Emscripten active, run the [five fixed encounter cases](engage.md), then the following commands. The opening suite automatically rotates 0%, 10% and 15% across seeds. Use separate files to preserve each batch.

```sh
lab=tests/outbreak/blackwood-combat
out=/tmp/blackwood-combat
python3 -B "$lab/study.py" opening --out "$out" --seeds 0,1,2,3,4,5,40,41,42,43,44,45 --jobs 2
for seed in 0 1 2 60 61 62
do
    node "$lab/opening.cjs" "$out/opening" "$seed"
done > "$out/serial.jsonl"
```

For a single scenario use `--case crossfire` or `--case opening`. The supplemental movement audit uses the same compiled opening fixture. Run `node /path/to/check.cjs "$out/opening"` from the repository root using the script in the evidence archive. Each path row holds elapsed milliseconds, Walker X and Y rounded to three decimals, animation and the one-shot animation flag.
