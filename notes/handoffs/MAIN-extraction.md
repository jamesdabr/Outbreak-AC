# Blackwood Solo extraction review

- Worker /root/director for MAIN-extraction, second owner-directed Solo workstream on 49a1f2ff. Continued from the lead's canboard placeholder and preserved the other workstreams' files, .gitignore and four question notes. No governance or ticket changes.
- Changed source/src/outbreakdirector.h. Added source/src/soloextraction.h and source/tests/soloextraction.cpp. No staging or publication.

## Acceptance evidence

- PASS on Linux with GCC 13.3.0. Run `c++ -std=c++11 -Wall -Wextra -Werror -pedantic source/tests/soloextraction.cpp -o /tmp/ob-main-soloextraction && /tmp/ob-main-soloextraction`. All six actual/alternate combinations keep the real site, each pair occurs twice, and the masks change at the three exact public deadlines. A simulated departure one millisecond before boarding pauses the countdown. Tests exercise the ten-second grace boundary, proportional decay, re-entry, full reset and permanent opening.
- PASS on Linux with Emscripten 7.0.0. Ran em++ -fsyntax-only against source/src/server.cpp with web/solo/build.py common C++ and port flags, OUTBREAK_BROWSER_SOLO, source/src, source/src/bot, source/enet/include and the existing generated checkpoint_layout.h directory on the include path.
- NOT RUN by this worker in a browser match. The coordinating agent owns integrated runtime, HUD and telemetry checks.

## Implementation status

Only fresh standing defenders within 32 horizontal units contribute to the shared 60-second countdown. Defense progress counts intervals with a defender at both ends. An empty sample immediately pauses progress, then after 10 seconds progress decays one second per second. Defense remains open once completed. The horde approach still extends to 80 units. Existing fixed seat logic includes recoverable survivors but excludes pending redeployments. Existing boarding radius and end conditions remain in the server.

## Integration and questions

Both HUD and CPU strategies consume the same candidate mask. The three possible sites appear with ten minutes left, one randomly selected false site disappears with seven left, and only the confirmed exit remains with five left. The observer receives no confirmed exit before the final phase. Each publish updates the changing defense clock, loadouts and waiting life status. The embedded server emits entry, departure and one boarding-open event. No additional asset, dependency or network format.
