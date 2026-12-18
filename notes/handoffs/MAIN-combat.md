# Blackwood Solo infected combat and movement

- Worker `combat`, owner-directed MAIN-combat on `49a1f2ff`. The existing browser playtest exception applies. No formal gameplay contract or ticket changes.
- Changed `source/src/soloinfected.h` and this handoff. Preserved the existing `.gitignore` edit, four unrelated question notes and parallel workstreams.

## Implementation status

Windup and impact check current positions and cover relative to the attacker's floor. The older impact ray started at world height 3 even on raised terrain. Infected can pursue bleeding survivors until expiry or a finishing blow. Existing base damage and attack timing are unchanged. Attempts, stalls, hits on infected and infected deaths emit events. The lifecycle code records damage received by survivors.

The pool supports 96 Walkers and three Predators, including at most one Apex per round. Searches share 16 reverse route tables. Each frame allows four local detour searches, rotating priority after the budget runs out. Two seconds of failed movement triggers a stall event and a route refresh. Every three seconds the placement pass considers at most 96 nearby nodes per active anchor and offers up to 20 distinct hidden candidates per occupied area. An idle Predator outside perception range can relinquish its slot after ten seconds if unseen. Spawning and retirement retain visibility checks.

## Acceptance evidence

- PASS on Linux with Emscripten 7.0.0. After sourcing the SDK environment, run the following from the repository root with `SOLO_BUILD` set to a configured browser build directory.

  ```sh
  PYTHONPATH=web/solo python3 -B - <<'PY'
  import build as b
  b.subprocess.run(['em++', *b.CFG['common_cxx'], *b.PORTS, '-DOUTBREAK_BROWSER_SOLO',
                    '-I'+b.os.environ['SOLO_BUILD'], '-Isource/src', '-Isource/src/bot',
                    '-Isource/enet/include', '-fsyntax-only', 'source/src/server.cpp'], check=True)
  PY
  ```

- PASS with a temporary GCC 13.3 C++17 AddressSanitizer and UndefinedBehaviorSanitizer harness including the actual header. Mocked world queries, movement, clients, server damage and event recording. At floor 8, a Walker 2.3 units away initiated a 400 ms attack. No early damage, 14 damage at impact, 1,050 ms cooldown. The same attack reduced 50 downed HP to 36. Dodges, lost sight, extraction, elimination and expired bleed timers prevented impact. Checked all five species, overkill accounting, obstacle detour, two-second stall reporting, the three-slot Predator limit, Apex uniqueness, unseen Predator slot reuse and rotating search limits with 99 blocked actors. This harness does not ship.
- PASS with `git diff --check -- source/src/soloinfected.h`.

## Integration and questions

No new dependencies, assets or network messages. Events use negative infected identifiers equal to minus one minus the pool index. The detail field for infected combat events is the species index. The separate lifecycle damage hook uses a negative species code for infected sources.

NOT RUN by this worker in a full browser round. The coordinating agent is handling integrated browser verification. In Blackwood Solo, approach stationary Walkers at ground level and on raised terrain, check that the attack and resulting health change agree, then repeat behind cover and after retreating during windup. Full-cap frame rates on macOS remain unmeasured.
