# CPU firefights

## Reproduce

Activate the project Emscripten environment. Run from the repository root, using a separate output directory for each revision.

```sh
lab=tests/outbreak/blackwood-combat
out=/tmp/pvp-before
python3 -B "$lab/study.py" pvp --out "$out" --seeds 0,1,2,3,40,41,42,43 --jobs 2
TRACE=1 node "$lab/pvp.cjs" "$out/pvp" 0 ambush
for axis in ew ns
do
    PVP_OPENING=1 node "$lab/pvp.cjs" "$out/pvp" "$(seq -s, 0 31)" "shotgun-$axis"
done > "$out/axis.jsonl"
```

The first command emits 288 JSONL rows. Add `--case truck` to run one layout. The direct Node command reuses that build and prints the event sequence to stderr. The last command measures the first shell only, up to 150 ms. It emits 128 more observations. Repeated seeds across studies are matched observations.

## Controls and measurements

[The fixture](pvp.cpp) places rested CPUs in the actual Highway Gate map 30 seconds into Make the Run. It uses existing [placement helpers](../blackwood-gameplay/downed.cpp), real collision and routes, 50 ms authority ticks, sensing, targeting, inventory, weapon resolution, down, revive and squad wipe rules. The [driver](pvp.cjs) controls initial geometry and kit, suppresses new population orders and removes unrelated squads and map pickups. It holds the Director's global Regroup flag off because removing 14 unrelated slots can trigger recovery before the second decision. Original routes, style-dependent combat, team slots and gunshot cues still apply. This isolates local fights and does not measure the natural frequency of hostilities.

Each seed gets both starting-side assignments. The first two teams trade positions, leaving a third approach fixed in crossfire. In unequal trials the rifle and pistol assignments also cross both side assignments. Other cases use rifles except the two shotgun tests. Both opponents start with 100 health and no armor. The default behavior is aggressive. The cautious control changes both styles. The far challenge gives each squad a ten-second-old hostility record, with no current attacker or location cue. Its control has no grudge. The infected case adds three Walkers behind each pair.

The first decision is due 50, 100 or 150 ms after placement, determined by seed and CPU slot. In duels those deadlines always differ. `firstSight` is the first sampled geometric opportunity within the 49-unit scan. `firstAim` is a targeted attempt, and `firstShot` counts an accepted firearm discharge matched to the attempt. `TRACE=1` also shows stance changes. Sight and aim timings can differ by one tick because CPUs move in slot order. A hit is a shell or round dealing positive rival damage, counted at most once across pellets and victims. `openingHp` is the first shell's total rival damage, zero when absent. Ammo includes all accepted firearm discharges in `rounds`. `pvpRounds` excludes fire aimed at infected. Distances are integer aim telemetry.

`coverBreaks` counts transitions from geometric sight to obstruction with a previous rival still within range. Either party can cause a break. `lateral` is absolute travel perpendicular to the prior facing during PvP, return fire, seek cover or break contact. This includes strafing. Neither measure proves intentional flanking. `switches` counts changing aim targets. `focus` counts accepted rival shots at the same target as another squad member's attempt within 500 ms. `aware` is the first decision reporting nearby visible infected. `winner` records the remaining squad once all rivals have died. A down alone never awards a win. Unresolved trials end at 15 seconds and contribute no time to the median observed first elimination.

## Original build

The table combines seeds 0–3 and 40–43. Each row has 16 trials except unequal with 32. The first-shot and first-loss columns give medians in seconds over trials with the event. The win column gives team 0, team 1, then unresolved. Team 2 did not win any crossfire trials. Mirroring preserves CPU identity and swaps its physical side. The repeated observations are paired by seed and do not establish population win rates.

| Layout | Trials firing | First shot | Rival hits / rounds | First loss | Squad wins / unresolved |
|---|---:|---:|---:|---:|---:|
| Close, 8 units | 16 | 0.05 | 113/563 | 10.25 | 4 / 5 / 7 |
| Medium, 20 units | 16 | 0.05 | 106/546 | 9.80 | 2 / 5 / 9 |
| Far, 44 units with hostility | 16 | 0.05 | 106/594 | 10.65 | 6 / 3 / 7 |
| Far, unprovoked | 8 | 1.075 | 52/247 | 13.10 | 1 / 2 / 13 |
| Cautious, unprovoked | 0 | — | 0/0 | — | 0 / 0 / 16 |
| Medium, north–south | 16 | 0.05 | 115/513 | 12.05 | 5 / 5 / 6 |
| Shotguns, east–west | 16 | 0.05 | 76/97 | 2.75 | 11 / 5 / 0 |
| Shotguns, north–south | 16 | 0.05 | 90/103 | 3.275 | 10 / 6 / 0 |
| Ambush, one facing away | 16 | 0.05 | 106/546 | 9.80 | 2 / 5 / 9 |
| Rifle and pistol, crossed | 32 | 0.05 | 217/1110 | 10.70 | 4 / 9 / 19 |
| Pairs | 16 | 0.05 | 229/1049 | 14.15 | 3 / 0 / 13 |
| Squads of four | 16 | 0.05 | 441/1992 | 12.40 | 0 / 0 / 16 |
| Cabin door | 16 | 0.05 | 115/406 | 8.30 | 9 / 5 / 2 |
| Cabin wall | 11 | 0.45 | 74/267 | 10.05 | 2 / 3 / 11 |
| Truck, two pairs | 16 | 0.05 | 226/967 | 12.75 | 4 / 3 / 9 |
| Crossfire, three pairs | 16 | 0.05 | 345/1677 | 13.075 | 1 / 0 / 15 |
| Pairs with six Walkers | 16 | 3.275 | 126/492 | — | 0 / 0 / 16 |

**Measured behavior**

- The rifle won eight unequal duels, the pistol five and 19 stayed unresolved. West vs east wins were 5 vs 8 in those trials. Winner counts are too small to infer map or equipment balance.
- All 16 doorway fights fired immediately at the first decision. The earliest wall shot took 300 ms. Cautious CPUs declined neutral fights and aggressive CPUs opened at 44 units only with prior hostility. Later shots in the neutral far case followed movement.
- In 4v4, 127 of 128 CPUs changed targets. There were 751 switches and 783 same-target shots within the 500 ms window. Fifteen rooms had a down, three had a first death and none lost a whole squad in 15 seconds. Movement across a firing lane averaged 94.7 units per CPU. In the truck test 56/64 CPUs lost sight to obstructions at least once, 58/64 tried to break contact or seek cover, and seven rooms saw an elimination. A high switch count can include legitimate retaliation or a target disappearing behind cover.
- Six Walkers delayed the first rival shot from 50 to 3,275 ms in the median pair encounter. All 64 CPUs reported visible infected, 333 rounds went to non-PvP fire, and infected caused zero HP loss. The reduced exposure to rivals came with 3/16 rooms recording a down, compared with 13/16 without Walkers.

**Confirmed defects**

In the ambush, one CPU looked directly away from its opponent. The rear-facing CPU fired first in all eight trials where its decision came first. No rival shot or damage had occurred, and the opponent was 20 units behind. In the other eight trials six had received damage and two had heard a miss before returning fire within 50–100 ms. The original scan required line of sight but ignored orientation. Every mirrored ambush reproduced the medium control's shot times and outcome.

The original CPU miss offset always moved the endpoint two units along world X and one unit up. A nominal miss shortened or extended an east–west shot and moved a north–south shot sideways. The production shotgun resolves every pellet geometrically. In matched 20-unit first shots, east–west dealt 3,045 HP in 64 shells, north–south 2,070 HP. Even though 44 vs 64 shells did some damage, 44 vs 24 took at least half the target's HP. The independent second half of the seed set, 16–31, gave 1,246 vs 636 HP. Use damage per shell to distinguish grazing pellets from centered hits. These are fixed openings, with no attempt to estimate a player's match-long shotgun advantage.
