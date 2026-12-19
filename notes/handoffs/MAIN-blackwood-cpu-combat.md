# Blackwood Solo CPU combat and threat prioritization

- Worker — Codex, coordinating chat. Owner requested P1 of the Solo playtest review under the existing Solo override.
- Base — 174773cd. Existing .gitignore edits and unrelated question notes excluded.
- Files — source/src/{outbreakdirector.h,outbreaksolo.h,solocombat.h,solosurvival.h}, source/tests/solocombat.cpp, web/solo/{README.md,telemetry.js,telemetry-scenarios.cjs} and this handoff.

## Implemented

Direct opponent damage gives CPUs a four-second preference for that visible attacker inside the existing scan radius. The CPU compares eligible attacks before selecting a target. Close infected and incoming attacks retain priority. Visible direct threats can interrupt rescue assignments. Under fire the local movement search favors lateral steps and positions that break sight, while retaining existing hazard costs and collision checks. A knife user can withdraw beyond melee reach. Boarding retains the short PvP range. Weapon damage, aim odds, fire delays, loot and reputation rules are unchanged.

CPU decisions report firearm attempts grouped by intended survivor, recent return fire and mean range. These attempts precede accuracy rolls and obstruction checks.

## Verification

- Run every web/solo/*scenarios.cjs with Node and compile each source/tests/solo*.cpp with g++ -std=c++11, then run each executable. All passed, including new targeting and telemetry assertions.
- Linux Emscripten browser build and --current passed. Headless Chromium loaded the production Blackwood round with 16 survivors and 16 common infected and reopened the saved report.
- Temporary instrumented Chromium fixture staged a cautious rifle CPU at (512,552), the human at (512,517) and an idle Walker at (524,552). A five-damage hit changed neutral restraint to return fire despite the Walker and a second rival at ten units. Moving the Walker to four units or staging a Stalker windup switched focus. Removing the shooter's fresh position or expiring the timer removed the preference. Friendly damage did not update it. The unarmed CPU withdrew. With the rifle restored at 16 units the fixture processed queued shots through the server until the human lost HP. All 13 checks passed. Forced positions and timing are absent from production.

## Outstanding

No full 15-minute Mac playtest or hardware performance measurement. Cover selection looks three units ahead and cannot guarantee safe cover. Launch ./play-browser.sh and check Settings → Director logs → CPU decisions for Aimed at You entries alongside damage received. Weapon acquisition and broader rescue behavior remain separate follow-ups.
