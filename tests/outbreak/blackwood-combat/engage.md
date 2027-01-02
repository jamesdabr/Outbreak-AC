# CPU encounters with infected

From the repository root, activate the project Emscripten environment and use separate output folders per revision. This probe extends the existing Blackwood gameplay lab. For a single trial, pass `--case surrounded --seeds 0`. Set `TRACE=1` when running Node directly for accepted rounds, intended targets, the nearest available threat, damage and downs on stderr.

```sh
lab=tests/outbreak/blackwood-combat
out=/tmp/blackwood-combat
seeds=0,1,2,3,40,41,42,43
python3 -B "$lab/study.py" engage --out "$out" --seeds "$seeds" --jobs 2
node "$lab/engage.cjs" "$out/engage" "$(seq -s, 4 35)" compass > "$out/axes.jsonl"
RUNNERS=1 node "$lab/engage.cjs" "$out/engage" "$seeds" > "$out/runners.jsonl"
```

Each case loads a fresh embedded Squads authority on Blackwood Checkpoint. The three human slots leave. One or four CPU survivors begin with full HP, no armor, and an immediate decision after deployment. The group starts together on a clear Highway lane except for the obstructed case at the Highway crate. There are no regional reinforcements or resupplies. A CPU can pick up the loose weapon in the resource trial. Real pursuit, hearing, route choices, weapon handling, collision, shot spread, cover checks, movement, wounds and squad wipes run in 50 ms steps. Stop at 12 seconds, squad death or last infected kill. A quiet disengagement can end with no shots. No one can redeploy within this window.

## Scenarios and baseline observations

The original working tree includes the prior gameplay improvements. Eight seeds per case produced 168 encounters with 216 CPU lives. These seeds produced cautious, opportunistic and objective profiles. The extra compass seeds also include aggressive profiles. Reusing a seed pairs the initial state. Diverging decisions can consume different random draws later in the encounter.

| Question | Case names | Baseline |
|---|---|---|
| Does bearing affect shooting? | east, west, south, north | At 18 units all 32 CPU lives engaged on the first tick and killed the target. The east and west group spent 49 rifle rounds, the north and south group spent 74. |
| Does the CPU see through obstructions? | close, far, crate | All eight close cases fired at 50 ms. At 34 units, four of eight fired during the window. The crate delayed first visible contact to a median 625 ms. Six of eight fired, each after gaining sight. |
| Does pack size change tactics? | five, ten, twenty | All 24 retreated. Four, one and four CPUs respectively fired. None took damage. |
| Can the squad cover a retreat? | squad, squad-mixed | Four CPUs vs 20 Walkers, or 10 Walkers plus a Stalker. Across 16 rooms, 49 kills on 267 rounds and no losses. Peak pair distance exceeded 90 units in both groups. |
| Is the CPU always aiming at the closest infected? | mixed and other multi-target cases | Across all cases, 58 of 282 rounds fired with at least two visible infected inside 25 units selected a different target from the nearest visible infected. The solo mixed group directed 36 of 37 shots at the Stalker. |
| Does the direction of pressure matter? | surrounded, ring-large, retreat, retreat-large | Encirclement by 10 or 20 killed 4/8 or 8/8 CPUs, respectively. No deaths with the same counts approaching from one side at a similar range. CPUs fired 35 rounds during frontal fallback and 80 during ring fallback. |
| How does remaining ammunition affect handling? | limited, reload, sidearm | With three rifle rounds and no reserve, only one of eight fired. Of the four that fired a last rifle round with reserves, all four completed a 2.5 s reload. With a loaded sidearm, all four drew the pistol instead, firing 12 pistol rounds. |
| Can a fleeing CPU rearm? | resource | All eight picked up the rifle on the escape lane. Median time to the first logged loaded decision was 800 ms. |

The compass probe stops after the first accepted shot of each cardinal trial. It isolates shot behavior before either combatant can choose a different route. Across 32 additional seeds, all 128 shots were accepted at 50 ms and a measured range of 17.74 units. East had 30 hits including six headshots, west 26 including two, and north and south each 24 with zero headshots. In eight seeds, rotating the same trial changed the hit outcome. The baseline miss helper displaced every endpoint by two units on the world X axis and one vertically. A nominal miss could continue along the line of fire and strike a Walker's head in one direction, while the same displacement passed beside a rotated target. This is a coordinate-frame defect. Seed 12 illustrates an east-only headshot, seed 14 a west-only headshot.

## Reading the output

- `firstVisible` is the first sample in the 32-unit visible pressure scan, including the initial placement. `firstShot` and `firstHit` are accepted firearm events. Null indicates no event before the stop. First-tick engagement measures a rested CPU with an immediately due decision. It does not establish a 50 ms reaction time in free play.
- `choices` uses the live close count, `nonNearest` compares the CPU's active cover marker with the nearest visible infected at shot resolution. Movement and earlier shots in that tick can affect the comparison. `switches` includes switching after a kill. `hits` counts rounds causing an infected hit and `headHits` reads the real impact callback. `headKills` counts only fatal headshots. `dealt` and `kills` include melee. `received` counts infected damage, with friendly damage separate.
- `escaped` requires three continuous seconds with no visible chaser inside 25 units and no visible infected inside 15 after entering fallback. It records a successful break at any point, including a later re-engagement. `encircledMs` counts all four quadrants occupied by visible infected within 12 horizontal units. `splitMs` counts ticks when any two standing teammates are over 42 units apart. This differs from the Director's follower-to-leader samples.
- `RUNNERS=1` uses five 20-Walker cases. The same seed orders the slots independently of the engine random stream. Exactly zero, two or three slots receive the standard running gait for the opening six seconds. Initial speed gives no targeting information. Normal wound and alarm effects still apply. Compare `percent` and `selected` within each case and seed. `tickMs` averages headless authority calls, including event callbacks but excluding post-tick observation. Concurrent builds, startup and process scheduling can dominate these short samples. Use serial room replays for performance conclusions.
