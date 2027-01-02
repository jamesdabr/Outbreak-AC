# Downed movement and rescue

Every room starts a new Blackwood Squads authority on the Checkpoint map. The casualty and helpers use the real CPU decision loop. The scripted initial wound goes through server damage and leaves the normal 50 downed HP. The encounter runs for ten seconds by default in 50 ms ticks, or until all tracked squad members have died. The [follow-up runs](README.md) repeat the same starts for 30 and 60 seconds. It uses the game's three-second revive, movement, infected perception, weapons, health, cover, hold validation and squad wipes. Only the designated initial threats and scripted arrival are present. The Director receives its samples, additional orders and ground supply are disabled, and the experimental runner switch is never activated.

## Reproduce

Run with the project's Emscripten environment activated. Use distinct output folders for the two source revisions. Run the report with one input for a single revision or two to verify matching trials and see gains and losses separately.

```sh
python3 -B tests/outbreak/blackwood-combat/study.py aid --out /tmp/aid-before --seeds 0,1,2,3,40,41,42,43 --jobs 2
python3 -B tests/outbreak/blackwood-tactics/aid-report.py /tmp/aid-before/aid.jsonl /tmp/aid-after/aid.jsonl
TRACE=1 node tests/outbreak/blackwood-tactics/aid.cjs /tmp/aid-before/aid 0 interruption-guard
```

The room seed sets the squad style, shot and movement randomness, and up to half a unit of variation in the approaching pack's starting distance. Matching seeds pair starting conditions. Decisions can change later random draws.

## Comparisons

The main patient starts on the Highway at (512,570). The default helper is four units west, healthy, with a 30-round rifle and 60 in reserve. All positions must pass collision checks. Every helper is an autonomous CPU.

| Cases | What changes |
|---|---|
| `quiet`, `approach`, `separated` | Same quiet rescue, with the helper starting 4, 21 or 37 units away. |
| `two-down-one-helper`, `two-down` | A second casualty ten units south, then an additional helper. Check serial and simultaneous holds. |
| `one-walker`, `few-walkers`, `many-walkers` | One, three or twenty Walkers approaching from the east. The first starts eight units away. |
| `one-wounded`, `few-wounded`, `one-low-ammo`, `few-low-ammo` | Same threats with either 28 helper HP or two total rounds. |
| `few-supported`, `many-supported` | Add two healthy rifle users to clear the same three or twenty attackers. |
| `interruption`, `interruption-wounded`, `interruption-guard`, `interruption-horde` | A Walker arrives 900 ms into quiet aid. Vary just helper health, the presence of a second helper, or the size of the attack. Neither the cancellation nor a retry is scripted. |
| `distant-danger`, `distant-two`, `stalker-help` | A helper 37 units away with one or two Walkers, or a Stalker with its real ability timers. Compare with `separated`. |
| `isolated-walker`, `second-threat`, `encircled`, `stalker` | No local helper. Compare a single attacker with a second approach from behind, eight surrounding Walkers or a Stalker. |
| `rifle-open`, `rifle-crate` | Translate the whole encounter along the Highway from the exposed lane to a crate. Both have a helper and a rifle user 18 units east. Verify the initial sightline. |
| `rifle-edge` | The isolated patient starts just outside the crate's shadow. A shooter uses ordinary inputs to fire once after 250 ms and then down the same lane from 1.35 to 2.35 s. The same timing applies to all rifle rooms. This tests escape from a fixed firing lane. |
| `stationary-walker`, `stationary-edge` | A human slot receiving no movement input occupies the same spot as the isolated CPU. The standing remote squadmate stays at (446,546) in all isolated trials to prevent an immediate wipe. The inactive human and the remote teammate have no rescue orders. |

## Reading the evidence

- Each JSON line covers one room. `changes` stores time, position, health, the actual decision label, current assignment, guard, rejected body, retreat and retry state. Downed samples include nearby and targeting counts, proximity, nearest kind and movement input. Standing samples include the last decision's visible threat count, pursuers, nearest distance and ammunition. These reveal the context of a transition. A shared rejection flag alone cannot distinguish every branch of a safety check.
- Recognition is the first observable reference to the casualty through an assignment, guard, cancellation or explicit unsafe-body decision. An early retreat can preempt this check. Reach is first physical access with line of sight, including zero for a helper already in place. A start requires an accepted server helper. A completion requires the real revive event after the entire hold. Broken holds are classified from the helper's observed state at release. Losing a patient to a finish is recorded separately. An assignment cancellation can precede the first hold.
- Results follow each initial down until its first revive, death or the observation limit. Pending means the casualty is still down. The ten-second window does not exhaust the minute-long Gather bleed timer. Separate counts show initial helpers still alive and tracked squad members standing at the end, including any casualties who fell again. The distant human anchor is excluded.
- Path length and peak horizontal step come from actual foot positions. Signed progress measures the change in distance to the original helper location for single-helper cases and net displacement away from the eastern line of approach. In rifle scenes, cover means the map geometry blocked the shooter's sightline at least once. Damage counts only HP lost after the staged down and before resolution. The stationary pairs measure damage avoided within the observed window. Survival measures stop at the observation limit for a still-living isolated patient.
- Guard fire counts rounds or infected hits by helpers on guard or alongside another accepted helper at the preceding tick. Intercepts count helper kills while a casualty was down. Neither metric proves a particular hit prevented a death. No test grants protection or commands a CPU to rescue.
