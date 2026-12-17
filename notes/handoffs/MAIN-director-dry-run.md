# Blackwood Director decision review

- Worker — Codex, owner-requested read-only prototype and generated states under the standing ticket override
- Phase — No P4 or T011 release or acceptance. Draft parameter values provide provisional ceilings.
- Base — f86f5ae7. Preserved the unrelated .gitignore change and three local question notes.
- Patch — Commit containing this review
- Files — source/src/{outbreakdirector.h,server.cpp,serverevents.h}, web/solo/{director.js,director-scenarios.cjs,index.html,serve.py,README.md} and this review

## Decisions worth reviewing

The default firefight begins with two local Walkers, four idle Walkers available elsewhere and two busy elsewhere. Eight are alive globally. Totals below include all regions and reflect proposed actions only.

| Generated situation | Redirected | New Walkers | New Predator | Decision |
|---|---:|---:|---|---|
| Quiet Gather | 0 | 0 | None | Hold |
| Gather gunfire | 2 | 0 | None | Investigate |
| Run firefight | 4 | 0 | None | Investigate |
| Same firefight, Overrun eligible | 4 | 4 | None | Overrun |
| Same Overrun roll, 12 alive | 4 | 0 | None | Investigate, save surge |
| One Walker slot free, no idle group | 0 | 1 | None | Partial response |
| 10 alive plus 2 pending, no idle group | 0 | 0 | None | Hold |
| Two concurrent firefights | 4 | 4 | None | Share one global budget |
| Active revive, recent down or recovery | 0 | 0 | None | Hold in that region |
| Unsafe sites, no idle group | 0 | 0 | None | Hold |
| Isolated player 7 during Run | 0 | 0 | Stalker | Single 30-second lead |
| Four survivors approaching the open exit | 4 | 2 | Apex | Converge |
| Same exit, prior Apex death or occupied Predator slot | 4 | 2 | None | Converge |
| Both rare rolls and sustained fire at the exit | 4 | 4 | Apex | Overrun and Apex together |

**Pacing finding.** At full population, an ordinary response can look identical to an Overrun. The evaluator now preserves the surge unless the local response exceeds the normal target. Two independent rare rolls can still stack at extraction. This is the hardest generated case. Playtest it before deciding whether to separate those events. A living Stalker also prevents an Apex arrival under the shared cap. The evaluator never deletes an existing Predator to make room.

## Implementation status

The embedded Blackwood solo server observes accepted gunfire, downs, team positions, health, revive helpers, life state, phase and revealed exit. The local JavaScript evaluator reads copies. It proposes no executable actions. It does not consume the engine's random sequence or change AI, combat, player slots or extraction. See the [inspection instructions](../../web/solo/README.md#inspect-the-director-dry-run).

Temporary rules use nine equal sectors, 12 shots in 15 seconds, local Walker targets of 4 in Gather, 6 later and 10 during an Overrun, and a 48-unit proximity check. Separate seeded rolls give 10% Overrun eligibility and 20% Apex eligibility. Eligibility is not a guarantee. Standard and Overrun recommendations carry 45 and 90 seconds of recovery respectively. The Apex counts toward the one active Predator limit. This first pass tests Stalker and Apex selection only.

Generated inputs supply simulated safe sites, availability, reservations and history. There is no live infected registry, site validator, persistent event executor, continuous tension model, Screamer or Brute selection or multiplayer implementation. Repeated snapshots are independent recommendations. No new runtime dependencies or network messages.

## Verification

- PASS on Linux x86_64, Emscripten and headless Chromium. Run `./play-browser.sh`, select Blackwood solo, fire during Gather and inspect `window.OUTBREAK_DIRECTOR`. Observed four teams of four, a null exit, 17 southwest shots, a hold for unavailable placement checks, zero commands and no browser runtime errors.
- PASS with `node web/solo/director-scenarios.cjs`. Twenty named scenarios and 1,456 combinations of living and pending Walkers, independently seeded rolls, Predator occupancy and site availability. Also checked replay, phase boundaries, stale event expiry, cross-sector proximity, malformed population, cooldown and round completion.
- PASS with `node web/solo/director-scenarios.cjs --json`. Parsed all twenty generated records. The owner can regenerate the ignored local copy by redirecting output to app_notes/director_scenarios.json.
- NOT RUN on macOS, multiplayer or a full 15-minute round. No claim about measured infected capacity.
