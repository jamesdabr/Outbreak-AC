# Blackwood Solo combat feed

- Worker — Codex, coordinating chat
- Scope — Owner-approved Solo HUD iteration under the standing override. No ticket or contract changes.
- Base — b97164a4. Existing .gitignore changes and four untracked question notes excluded.
- Files — web/solo/{index.html,combat.js,combat-scenarios.cjs,README.md} and this handoff.
- Reference — commit containing this note.

## Acceptance evidence

- PASS — Run each web/solo/*scenarios.cjs with Node. Combat scenarios cover filtering, ordering, capacity, independent expiry and warning selection.
- PASS — Linux x86_64 VM, headless Chromium at 1088 × 612. Launched the existing Blackwood browser build with 16 players, injected six combat events, verified five lines aligned below the squad, checked the rifle icon and observed expiry. Temporary screenshot /tmp/obweb/feed.png.
- NOT RUN — Full match or macOS playtest.

## Implementation status

The live HUD shows up to five entries for eight seconds each, fading in the last two seconds. Team colors, weapon icons, special kills, survivor downs and deaths, local squad revives, wipes and reputation use existing events. The test injected sample events only in the browser session.

## Integration and questions

No dependencies, radio changes or new engine events. Weapon icons require a weapon ID, which special infected kill events omit. Start ./play-browser.sh and select Blackwood. Watch the left column below the teammate list during combat.
