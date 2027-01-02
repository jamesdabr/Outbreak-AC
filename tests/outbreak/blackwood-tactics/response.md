# Squad response to changing pressure

Run the paired experiment twice from the repository root, once per revision. Use a separate output directory for each. The helper reuses the combat lab and its test-only Walker gait switch.

```sh
lab=tests/outbreak/blackwood-combat
out=/tmp/blackwood-tactics
python3 -B "$lab/study.py" response --out "$out/before" --seeds 0,1,2,3,40,41,42,43 --jobs 2
# After the change
python3 -B "$lab/study.py" response --out "$out/after" --seeds 0,1,2,3,40,41,42,43 --jobs 2
python3 -B tests/outbreak/blackwood-tactics/response-report.py "$out/before/response.jsonl" "$out/after/response.jsonl"
```

Pass `--case thirty --seeds 0` to replay a single room. The report also accepts one JSONL file. It checks that the four timed interventions have matching earlier events and decisions whenever their controls are present. Comparisons across builds require matching scenario keys, seeds, squad styles, actor placement, starting resources and decision delays. Random draws can diverge once decisions differ.

## Setup

Each room loads the real embedded Squads authority and Blackwood Checkpoint. Human slots leave. The observed squad uses CPU slots 3–6, a staggered first decision at 50–150 ms, and its assigned profile. The seeded set covers cautious, opportunistic and objective squads. When present, the other four CPUs use slots 7–10. Distant squads, map loot and unrelated reinforcements are removed. Regional planning still runs, with the global rebuilding and crossing prompts disabled to isolate the encounter. All participants use production collision, pathfinding, perception, aiming, damage, pursuit, life states and rescue checks.

The encounter starts at 90 seconds into Gather and runs in 50 ms steps for 18 seconds or until the observed squad is dead. The shorter window excludes redeployment. The default group faces north on the highway at (512, 576). The leader starts 13 units from the first row of five Walkers. The squad starts with 100 HP, no armour and a rifle with 30 loaded rounds and 60 in reserve. Nothing in the test tells a CPU which case is running.

| Pair | Change |
|---|---|
| five → dry | Three rounds per member with no reserve. |
| five → wounded → armour | The two frontmost selected slots start on 40 HP. The armour case gives those two 25 armour each. |
| five → running | The opening five use the existing running gait for six seconds. Wounds and alarms still work. |
| five → stalker | Add a Stalker. Live deployment initializes its ability timers before placement on the approach. |
| five → detached | One member starts 54 units west of the leader. |
| five → thirty | Five extra rows of five, beginning behind the first row. |
| thirty → pincer | Rotate successive rows onto the east and west approaches while keeping each row's radius. |
| thirty → cabin | Translate the encounter to the west cabin. The escape lane runs through the south door toward crates. |
| thirty → loss | At 600 ms, apply a scripted lethal wound to the standing leader. The authority resolves the down, aid and any finish. |
| thirty → break → return | At three seconds, remove the surviving staged Walkers without scoring. The return case then inserts one Walker at ten seconds, 15 units from the current leader, using the first legal pad clear of squadmates. |
| duel → arrival | Two opposing squads with a recent feud. Thirty Walkers enter from the east after 600 ms of live PvP. |

The two scripted pressure changes isolate recovery and reengagement. They do not estimate how often a horde will naturally disappear or a new attacker will arrive. Positions for the second contact are relative to current play. A successful return requires the real kill event for the new Walker.

## Reading the evidence

- **Far** measures standing follower time over 42 horizontal units from the current leader. **Split** means any standing pair exceeds 42. **Reunited** requires all four standing, no active fallback and every pair within 30 after a split. Time to reunite is conditional on success.
- **Isolated** counts distinct members who had support within 42 and then spent at least a second with no standing mate within 42. It is a proxy for separation, not an inference about intent. The last standing player is excluded. The initially detached member must first rejoin to count.
- **Starts** counts actual entries into a routed fallback. Local dodges and covering shots are separate. **Restarts** count a new entry within 1.5 seconds of leaving the last one. A short exit or a restart can be justified when pressure changes. First-second retreats against the easy pack are a diagnostic for excess caution.
- **Aligned** measures time with at least two moving members in fallback whose unit movement vectors have a mean length of at least 0.8. This measures actual collective direction, even when actors aim elsewhere. It can also reflect a narrow corridor.
- **Together** means all four stood within 42 of one another after a fallback and each accumulated three consecutive seconds without a visible chaser inside 25 or visible infected inside 15. A room with no fallback cannot score this outcome. **Caught** records a natural down before a fleeing CPU's first clean break. Unresolved escapes include trials censored at 18 seconds. A **post-break kill** requires an infected kill after that member broke contact and left fallback.
- HP lost includes real damage to the observed squad, including finishes. It excludes the scripted wound. Fallback damage uses the last observed standing state before each damage event. Cover time measures the cover action labels, which can include aiming without a clear shot. Survival, deaths and remaining downed players are separate outcomes.

Each member's `transitions` array retains the initial sample followed by changes in action, leader, fallback state or fallback destination. Each row contains elapsed milliseconds, action, x, y, standing leader ID, visible count within 25, pursuers within 25, nearest visible distance (33 if unseen), earliest targeted contact in ms (60000 if none), HP, armour, ammunition from the latest decision callback, visible ready allies, fallback flag, goal x and y, pack readiness, earliest attacker's kind, gait speed and unsafe-patient flag. A goal may be stale while holding a shot. These snapshots are taken just after a tick, so movement and other actors' decisions can change the evidence between a choice and its sample. Event rows retain time, event, actor, target, value and detail from the live authority. The extra observation work exists only in the test.

## What the baseline exposed

At seed 0 the front CPU fled five ordinary Walkers after 50 ms. Four were pursuing it. Two teammates initially covered, then also fled as attention shifted. Six fallback starts occurred before the squad killed the final Walker at 12.75 seconds. Across eight seeds the squad killed all 40 with zero HP lost, yet 19 of 32 members used long retreats. The dry variant produced 41 starts and just two kills.

The sustained front and pincer cases each recorded 21 quick restarts. Only three and two squads respectively cleared together. All 32 actors crossed the cabin's southern edge, yet only one cabin squad cleared together. Every squad cleared together when pressure was lifted at three seconds. All eight return squads killed the new contact. This distinguishes trouble staying together under continued pressure from the ability to respond after a clean break.

The original fallback code considered a teammate's **starting** retreat position within 35 units when rewarding compatible destinations. On later route choices this can exclude a nearby member who has already moved away from that starting point. A four-second regroup label can also describe continued movement toward the actor's own original fallback. Compare actual positions and fallback destinations alongside the action text.
