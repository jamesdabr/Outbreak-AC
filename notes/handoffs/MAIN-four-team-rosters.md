# Ticket handoff

- Worker: coordinating chat /root.
- Ticket / revision: direct owner instruction, December15,2026: four teams with a
  maximum of four players per team. No broader survival implementation requested.
- Phase / contract revisions: inspected MVP README/GOVERNANCE/CONTRACT/PARAMETERS/
  INTERFACES and P1; this owner-directed roster milestone is documented separately
  in docs/teams-test.md. Historical8-player MVP documents were not edited.
- Base commit and pre-existing edits:0e97ecd0, clean checkout before this change.
- Changed files: source/src/{outbreakteams.h,entity.h,protocol.h,protocol.cpp,
  server.h,server.cpp,client.cpp,clientgame.cpp,clients2c.cpp,scoreboard.cpp,
  renderhud.cpp,rendermodel.cpp,Makefile}, source/src/bot/botmanager.cpp,
  source/tests/outbreakteams{,_server}.cpp, config/{scripts.cfg,
  menus_multiplayer.cfg,outbreak-teams-server.cfg}, docs/teams-test.md and this note.
- Commit reference: subsequent four-team implementation commit, following the
  owner's existing main/local-playtest delivery workflow.

## Acceptance evidence

PASS: all70 native client/server/ENet/test translation units compiled using Linux
x86_64/g++13; native client and standalone server linked. Existing empty-format
warnings remain. Dependencies were extracted into /tmp/outbreak-team-deps; no
system packages or project dependencies were installed/added. Build artifacts and
logs: /tmp/outbreak-teams-build. No performance/hardware capacity claim.

PASS: source/tests/outbreakteams.cpp under AddressSanitizer/UndefinedBehaviorSanitizer:
four distinct identities,16 allocations, fifth-slot/full-lobby rejection, slot
release, spectator/skin bounds and legacy IDs.

PASS: source/tests/outbreakteams_server.cpp includes the production server code.
AddressSanitizer/UndefinedBehaviorSanitizer checks passed for16 simulated members,
loading/dead reservations, fifth-player/admin denial in open/private/match modes,
failed-switch retention, respawn identity, spectate/disconnect release/rejoin,
production SV_SWITCHTEAM packet handling, no balancing/shuffle, fixed4 match limit
and safe transition back to a legacy two-team mode. No sockets/workers are started
by this test. Test entry point: make -C source/src CXX=g++ test-outbreak-teams.

PASS: actual native client loaded mode22 on ac_desert, switched GREEN/GOLD,
reported both names/IDs and opened the new team menu/scoreboard without error.
/tmp/outbreak-teams-build/engine-smoke.log. This used SDL offscreen; no visual
camera/HUD/art acceptance is claimed.

PASS: real loopback ENet dedicated server with three native clients. Two GREEN
members and one GOLD member agreed on both rosters. GREEN team-chat probes reached
both GREEN clients and never GOLD; GOLD's probe never appeared at GREEN clients.
All clients exited normally; the owned server was stopped with SIGINT and reaped.
/tmp/outbreak-teams-build/network-{server,client1,client2,client3}.log and temporary
reproduction driver /tmp/outbreak-teams-chat-smoke.py. These are real clients driven
by scripts, not human participants.16 connected clients/humans were NOT RUN.

PASS: original extraction round unit regression and git diff --check.

## Implementation status

Implemented: dedicated mode22/OBT with four active teams (CLA,RVSF,GREEN,GOLD), four
slots each, smallest-available autoassignment and server-validated selection;
loading/dead players reserve slots, all-full arrivals remain spectators, no
mid-play shuffle, correct team identity/chat/spectator comparisons, four roster
headers/colors/counts/name tags, native third-person presentation, mode/team menus.
Stock actor skins are safely reused through a separate two-skin index; no new
character art. Existing stock mode/team wire IDs retained. Fork protocol changed
to-1301 so incompatible old builds cannot silently join. Default server connections
increased to16; the private profile example allows20 for observer/full-roster checks.

Simulations:16-member capacity/packet-handler tests use in-memory local clients.
Actual network evidence: three native clients, only GREEN/GOLD rosters populated.
Incomplete:16-client network/human load/playtest, browser rebuild/gateway runtime,
new art and visual quality review, team-specific spawn clusters, integration of
multiplayer extraction. No frag-based extraction wins are awarded by the team test.

## Integration and questions

No new dependencies/assets. Rebuild both native targets. The private team-test
server profile disables account authentication; normal server checks remain.
Native /connect to explicit127.0.0.1/localhost may proceed without a local account,
while a server requiring authentication still refuses it (observed during an early
harness configuration failure). Other hosts retain their existing account setup.

Exact local/loopback commands and cases: docs/teams-test.md. Old browser/native
build outputs remain historical and need rebuilding before reuse. This handoff
does not change phase/ticket acceptance statuses.
