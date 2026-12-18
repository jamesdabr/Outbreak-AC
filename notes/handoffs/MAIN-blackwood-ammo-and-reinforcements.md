# Blackwood Solo ammo and reinforcements

- Codex, owner-directed browser solo follow-up to d2d5b303. No ticket or contract revisions.
- Preserved unrelated .gitignore edits and four untracked question notes.
- Changed source/src/{server.cpp,solohandling.h}, web/solo/{director.js,director-scenarios.cjs,index.html,README.md} and README.md.

## Implementation status

Downs, recent downs and revives no longer stop district reinforcements. Normal regional cooldowns, population limits and spawn safety remain. The Director continues to record down and rescue activity.

The embedded server gives fresh pistols 20 loaded and 40 spare rounds, and assault rifles 30 loaded and 60 spare. Matching map pickups add the reserve amount when approached with the gun equipped. They use the existing respawn timer and require moving out of reach before another automatic pickup at the same spot. The same rules apply to CPUs. Manual pickup, timed reloads and slot changes remain available. Dropped guns give at most their remaining ammunition up to the normal bonus, then disappear permanently.

## Acceptance evidence

- PASS via node web/solo/director-scenarios.cjs, including gunfire during a revive, scheduled hordes during downs and revives, regional cooldowns and 8,976 population combinations.
- PASS on the Linux Emscripten build. Run ./play-browser.sh and choose Blackwood Solo. Take a pistol with E, equip it and walk over a second pistol. With no shots fired the HUD should read 20 / 80. Repeat for an assault rifle and expect 30 / 120.

- PASS in a temporary Chromium fixture with a map pickup staged beside the player and the clock advanced for respawn and reload. Observed 20 / 40 → 20 / 80 and 30 / 60 → 30 / 120. No repeat award while stationary. After spending five rounds per gun, reloads produced 20 / 75 and 30 / 115. Switching back retained 20 / 75. The fixture is outside the shipping build.

## Integration and questions

No new dependencies or network messages. The magazine sizes apply to Blackwood Solo only. Full-round difficulty and macOS performance remain unmeasured.
