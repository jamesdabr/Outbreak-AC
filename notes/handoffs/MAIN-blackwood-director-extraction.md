# Blackwood Solo Director extraction

- Codex, owner-directed browser solo follow-up to e3074619. Supersedes the first-extraction rule. No ticket, phase or contract edits.
- Preserved unrelated .gitignore changes and four untracked question notes.
- Changed README.md, source/src/{outbreakdirector.h,outbreaksolo.h,server.cpp,soloinfected.h} and web/solo/{README.md,director-scenarios.cjs,director.js,field.js,index.html}.

## Implementation status

The Director chooses a shared seat count once at the start of the final phase. It counts standing and recoverable players and their represented squads. Provisional shares for one through four squads are 100%, two-thirds, 60% and half, rounded up with a two-seat minimum for multiple squads. The server enforces that limit and a shared 30-second defense countdown triggered by approach within 80 units. Each extracted survivor wins. Time expiry, no standing survivors or a full exit ends play.

The Director groups defenders across district boundaries, reserves capacity for an exit horde and counts active Walkers near actual survivor positions. The server can retire distant, unseen zombies after ten seconds outside a 130-unit radius of every survivor. The HUD and local history show seat and boarding updates. Logs include retirements and final winners. No network changes or new dependencies.

## Acceptance evidence

- PASS on Linux with the repository Emscripten browser build. Run ./play-browser.sh and select Blackwood Solo. During the final phase, approach the exit, wait for boarding and enter. Review Settings → Director logs.
- PASS via node web/solo/director-scenarios.cjs. Includes variable team counts, fixed seats, exit reserve, a lone defender, multiple squads across a district boundary, stale player positions, retirement reporting, nearby redirects and 8,976 population combinations.
- PASS in a temporary accelerated Chromium fixture. Jump to 600000 ms with 16 living players across four teams. Keep CPU 01 in the exit, then move all remaining players there after 35 seconds. Observed eight seats, an exit wave, no boarding before 630000 ms, seven seats left after the first extraction and eight total winners at results. The forced positions, timing and survival overrides are outside the shipping build.

## Integration and questions

The countdown continues if defenders leave. Simultaneous arrivals use server order. Existing active zombies and safe-site checks can reduce a wave. The controlled test verifies round logic and spawning. Natural CPU survival, difficulty and performance across a full real-time round on macOS remain unmeasured.
