# Blackwood Solo player lives

- Worker /root/lives, owner-directed MAIN-lives workstream at 49a1f2ff. The coordinating lead assigned this playtest under the owner's Solo exception. No ticket or phase edits.
- Changed source/src/server.cpp, server.h and new sololives.h. Left the existing .gitignore, four question notes and other agents' files in place.

## Implementation status

Blackwood survivors have three total lives and 50 HP when downed. A teammate revive preserves life count. Rival and infected hits can finish a downed survivor. Bleed or finish consumes one life. With a standing squadmate, a return is scheduled after 30 seconds only when the deadline is strictly before the final phase. A wipe eliminates the remaining downed and waiting players. The server resolves these cases before revives and suppresses client-requested respawns while locked. The standard spawn path resets equipment and the spectator lock. No cross-team rescue in Solo.

The lead also assigned server-side exit marker gating, the boarding predicate call and extraction logging. The gameplay changes are scoped to browser Solo. There are no new network messages, external dependencies or assets.

## Acceptance evidence

- PASS on Linux. Emscripten syntax-only server compile using web/solo/build.py common flags, Solo profile and generated headers. Standalone syntax passed with g++ -std=c++17 -fsyntax-only -DSTANDALONE -I. -Ibot -I../enet/include -idirafter ../include server.cpp from source/src. Two existing empty-format warnings remain.
- PASS in an isolated Chromium fixture. A temporary instrumented server linked against cached browser client objects ran 23 checks. These covered 50 downed HP displayed by the client, friendly finish rejection, normal revival, enemy and zombie finish, bleed, 30000 ms scheduling, denied early spawn, knife-only CPU returns, third death elimination, cancellation of a pending return on squad wipe, local spectator locking, local spawn acknowledgement with 100 HP and knife, and denial of a return due at 600000 ms. The fixture drove serverdamage and advanced timer fields instead of waiting in real time. It did not exercise weapon raycasts. Temporary evidence is in /tmp/obweb/lives_stage and /tmp/obweb/lives_run.log on the build VM.
- NOT RUN by this worker. Full integrated round and macOS playtest. The lead handles HUD, browser asset integration and final review.

## Integration and questions

Reproduce in Blackwood Solo with a standing teammate. Allow enemies to deplete normal and then downed health, wait 30 seconds and inspect the knife-only loadout and remaining life count. Repeat with a teammate rescue and then a squad wipe. Server query functions sololives and soloredeploy are declared by the lead. Actor IDs for infected are negative and species are encoded as minus one minus species index on damage events. Details -10 and -11 denote bleed-out and squad wipe respectively.
