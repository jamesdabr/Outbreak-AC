# Blackwood Solo survival, pacing and extraction

- Worker — Codex, coordinating chat. Owner requested P3–P5 of the Solo gameplay review under the existing Solo override.
- Base — 2a9e5289. Existing .gitignore edits and four unrelated question notes excluded.
- Files — source/src/{outbreakdirector.h,outbreaksolo.h,server.cpp,solofactions.h,soloinfected.h,sololives.h,solosafety.h,solosquad.h,solotactics.h}, source/tests/solosafety.cpp, web/solo/{README.md,director.js,field.js,finale-scenarios.cjs,telemetry.js} and this handoff.

## Implementation

- P3. CPUs evaluate danger at the casualty and around themselves, abandon exposed approaches and withdraw from unfavorable engagements. One friendly down triggers caution for 20 seconds. Repeated downs within one minute or an attributed friendly death trigger distrust for a minute. The separate two-death Rogue rule and human controls remain in force.
- P4. Record the surviving groups and recoverable roster. Early permanent losses reduce routine population targets, optional CPU engagement and convergence. Leaders initially favor distinct adjacent hubs. A returning player without ammo can ease patrols for up to 20 seconds. Sustained gunfire still draws hordes. No forced deaths, revivals or guaranteed survivor counts.
- P5. The Director distinguishes contested, squad and solo defense, splits spawn candidates across defenders and ranks hidden approaches by direction. During unopposed defense some Walkers use consecutive sightings to intercept. Progress at 40 and 20 seconds remaining increases unopposed pressure. No change to caps, Apex eligibility, seats, 60-second defense, pause and decay, boarding or winner rules. Director decision logs and the round review record pacing and trust changes.

## Verification

- Run each web/solo/*scenarios.cjs with Node and compile and execute each source/tests/solo*.cpp with g++ -std=c++11. All passed. Added tests for trust decay, local numbers, hub distribution, permanent versus recoverable losses, return relief, loud fire, finale selection, accepted approaches, seats, caps, boarding and exported text.
- Built via python3 -B web/solo/build.py /tmp/obweb/build-out in Emscripten on Linux and checked --current. Production headless Chromium entered Blackwood with 16 survivors and exported an interrupted report.
- Temporary instrumented browser scenario near (512,552) passed 20 checks. Staged down, recent fire, acid, infected target, revive, repeated friendly down, warning and Rogue. Forced roster losses and advanced time through three exit scenarios. Confirmed seat retention and observed one Walker lead a moving target and stop leading a stationary one.
- A second fixture passed 16 checks through the normal round update. It exercised a loud district, candidate reveals, accepted exit spawns, defense, pause, decay, resumption, no early escape, first escape with rivals still playing and the full-seat ending. Positions, elapsed times and rosters in these two fixtures were controlled. No fixture code is in the release.
- A normal opening minute with a stationary human (seed 2881811548) recorded 15 first loaded weapons. A CPU friendly down at 0:33 triggered caution and an infected finish at 0:41 triggered distrust and the final warning. At one minute 14 CPUs were standing with ammunition and two survivors were queued, including the human. The exported report counted all 16 as still in contention.
- After that run, added a CPU firing lane check. A third browser fixture passed 15 checks including holding fire and repositioning behind an ally, resuming when the lane clears, target priority and server damage to a human. The shot's final trajectory can still cause friendly damage.

## Outstanding

One opening minute and staged finales cannot establish full-round balance, hardware performance or squad survival rates. No full 15-minute Mac run. Use ./play-browser.sh and inspect Settings → Director logs → Round review and CPU decisions. Compare Match pacing, time of wipes, interrupted rescues, defense visits, horde attempts and hits across multiple seeds.
