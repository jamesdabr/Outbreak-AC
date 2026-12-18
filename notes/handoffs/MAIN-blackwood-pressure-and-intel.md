# Blackwood Solo pressure, extraction and map information

- Codex, owner-directed browser solo follow-up to efb57ee2. No ticket, phase or contract status changes.
- Excluded the pre-existing .gitignore changes and four question notes.
- Changed README.md, source/src/{main.cpp,outbreakdirector.h,outbreaksolo.h,server.cpp,soloinfected.h} and web/solo/{README.md,director.js,director-scenarios.cjs,field.js,index.html,serve.py}.

## Implementation status

The embedded Blackwood Solo server ends on the first valid extraction. If several qualify in one update, the first in server order wins. Time expiry without an extraction is a loss for everyone. Tab counts downed survivors until they bleed out and shows no opponent rows. Squad positions and four-second enemy firing positions feed the map. CPU patrols use shorter destinations, regroup around a standing squad leader and can investigate recent shots.

The Director can fill up to 32 Walker slots and one Predator slot. Hordes share this budget. The first opportunity is at 45 seconds. A successful wave defers the next opportunity for 75 seconds. Safe sites and recovery still apply. Settings displays up to five local round histories on the same browser origin. Port 54614 is preferred for persistence. No external logging, network protocol changes or new dependencies.

## Acceptance evidence

- PASS on Linux with the repository Emscripten build and headless Chromium. Run ./play-browser.sh, select Blackwood Solo, capture the mouse and hold Tab. Observed 4 | 16, Cedar Heights, three teammate bearings and 16 Walkers in the production build. Reloading retained an interrupted log.
- PASS via node web/solo/director-scenarios.cjs. Twenty scenarios, 8,976 population combinations and wave scheduling checks including rejected and accepted orders.
- PASS in a temporary accelerated browser build. At 75 seconds of simulated play, advance to 615000 ms and place two active CPU clients at the selected exit with fresh positions in the same update. Only CPU 01 extracted. The result log kept 615000 ms. A horde appeared at 52020 ms. The fixture is outside the shipping build.
- PASS in the rebuilt accelerated fixture with the human and CPU 01 at the exit together. Only the human extracted, the dialog showed You win and the history recorded the result.
- PASS in browser fixtures for the no-extraction results dialog, four-second shot expiry, five-entry history, selection of older logs and clipboard equality with permission granted. Clipboard denial leaves text selected for manual copying.

## Integration and questions

The port fallback has separate storage. Storage quotas may shorten history. Playtest on macOS for actual frame rate, difficulty, squad cohesion and encounter frequency. A full real-time 15-minute soak and online play were not tested.
