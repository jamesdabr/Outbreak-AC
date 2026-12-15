# Ticket handoff

- Worker: coordinating chat /root.
- Ticket / revision: direct owner approval, December 15, 2026: a standard 15-minute
  round split equally into Gather, Make the run and Attempt to exit; extraction
  opens in the last phase, extracted players win and nobody extracting means all lose.
- Phase / contract revisions: inspected MVP README/GOVERNANCE/CONTRACT/PARAMETERS/
  INTERFACES and P3. This narrow owner-approved baseline is documented in
  docs/rounds-test.md without changing historical MVP/ticket status files.
- Base commit and pre-existing edits: a13cd28c; clean checkout before this change.
- Changed files: source/src/{outbreakround.h,entity.h,protocol.h,protocol.cpp,
  protos.h,server.h,server.cpp,serverevents.h,clientgame.cpp,clients2c.cpp,main.cpp,
  renderhud.cpp,scoreboard.cpp,Makefile}, source/tests/outbreakround{,_server}.cpp,
  config/scripts.cfg, docs/{rounds-test.md,teams-test.md} and this handoff.
- Commit reference: subsequent round implementation commit in the existing
  owner-authorized main/local-playtest delivery workflow.

## Acceptance evidence

PASS: all 71 client/server/ENet/test source units compiled with Linux x86_64/g++13;
normal native client and dedicated server linked. Final main/clientgame units
were rebuilt/relinked after the local pause/speed fix. Existing empty-format hook
warnings remain. Temporary artifacts: /tmp/outbreak-round-build. Existing native
libraries were read from /tmp/outbreak-team-deps; no project dependencies added.

PASS: production timing unit checks assert 300000/600000/900000 ms boundaries,
exclusive deadline, extraction window, marker bounds and result variants.

PASS: source/tests/outbreakround_server.cpp exercises actual server code with
simulated clients. Includes forced duration despite 1/99-minute map arguments,
host-only Gather exit placement, protected snapshots, closed/open boundaries,
dead and stale positions, zero/one/multiple extracted players, duplicate awards,
exact-deadline rejection, blocked terminal combat/spawn (including in-flight old
spawn ACK), winner disconnect, restart and blocked pause/early intermission.
AddressSanitizer/UndefinedBehaviorSanitizer run passed. Production four-team server
regression also passed against the rebuilt units. No human/load claim.

PASS: actual paired native clients and loopback dedicated server traversed all
three phases, with a real server-position exit mark. One extracted player received
YOU WIN, the other YOU LOSE, and both reported Winners:1. This used separately
named *-fast binaries with explicit OUTBREAK_TEST_PHASE_MS=10000 in the timing
translation units, not a normal-duration or 15-minute wall-clock playtest.
Source/logic matches production; normal/default timing is unchanged by that test.
Logs: /tmp/outbreak-round-build/network-{server,client1,client2}.log.
Reproduction driver: /tmp/outbreak-round-network-smoke.py. Owned processes were
stopped/reaped; no service left running.

PASS: the final normal native binary loaded mode22, reported 14:59/Gather04:59,
then 14:57/Gather04:57, and accepted the host's exit marker. Attempts to set paused1
and gamespeed10 yielded settings0/100 and did not stop the countdown. Evidence:
/tmp/outbreak-round-build/normal-final-client.log. The run was SDL offscreen;
no visual camera/HUD quality or human-playtest claim.

PASS: git diff --check. No generated binaries, profiles, credentials, dependency
packages, recordings or test timing settings are included in the source commit.

## Implementation status

Implemented: fixed 15-minute server round in mode22 with 5/5/5 phases, replicated
clock/exit/outcome snapshots, phase/countdown/result HUD and console query,
host/admin-placed prototype exit during Gather, final-phase-only extraction using
a fresh server-received foot position, terminal extracted-player event/spawn
suppression, deadline resolution, results then normal 10-second intermission and
same-map restart, full round-state reset, local/multiplayer pause/speed protection.
Team cap and rosters remain; extraction success is individual, never frag-based.

Simulations: boundary and server admission/event tests use in-memory clients.
Actual network evidence: two script-driven native clients, accelerated timing.
Not run: a full 15-minute human match, 16-client load, browser/gateway rebuild,
visual quality acceptance. Non-extracted combat/respawn rules and client-reported
movement remain the current engine behavior; authoritative movement/life-state
expansion is separate work. No new loot/AI/building mechanics.

## Integration and questions

New server-only SV_OUTBREAKROUND snapshot and host request SV_OUTBREAKEXIT; protocol
bumped to -1302, so rebuild both native targets. No new dependencies or art. The
prototype exit is marked by /outbreaksetexit during Gather and resets every round.
/outbreakroundstatus reads the server-derived phase, countdown and outcome. User
instructions and limits: docs/rounds-test.md. Existing browser outputs are not
updated. Phase/ticket acceptance statuses were not changed by this handoff.
