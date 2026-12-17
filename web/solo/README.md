# Outbreak solo in the browser

From the repository root on macOS or Linux, run `./play-browser.sh`. You need Git, Python 3.10 or newer, and a desktop browser with WebGL and mouse capture. Use Chrome or Chromium for the first playtest.

The first launch needs internet access and can take several minutes. The script uses Emscripten 7.0.0, downloading it if needed, and builds the game locally. It caches tools and build files in `~/.cache/outbreak-browser` or under `$XDG_CACHE_HOME`. Leave Terminal open. If you want to choose the browser yourself, use `./play-browser.sh --no-open` and open the printed local address.

1. Select **Blackwood · Three exits** or **Desert Village**. Use **Settings** to adjust sensitivity or lower the resolution.
2. Choose **Play solo**. The round starts when the map loads. Click inside the game to capture your mouse.
3. Hold **Tab** to see all four squads. You play on Red with three CPU teammates against twelve CPU opponents.
4. Press **Esc** to release the mouse. **Back to menu** discards the match. Press **Ctrl+C** in Terminal to stop the launcher.

Move with **WASD**, aim with the mouse, fire with left click, reload with **R**, jump with **Space**, and crouch with **C**. Hold **F** near a downed teammate for five seconds to revive them.

Each phase lasts five minutes. Gather supplies, follow the exit direction when the clock reaches 10:00, then enter the extraction area after it opens at 05:00. Only players who extract win. If nobody extracts, everyone loses.

## Explore Blackwood

Choose **World map** in the menu or hold **M** during play. The red dot shows your position, blue diamonds mark possible starting areas and green circles mark the three extraction sites. The map is north up. Choose **Exit details** for the [central site plan](checkpoint.svg).

The 1,024 × 1,024 grid now includes an outer ridge and a 16-unit solid engine border. Each corner has four spawn slots, a paved approach to a crossroad and a secondary route. The north and south crossroads meet the central highway. Pine Trail and Freight Road bypass the center to the west and east. Cedar Heights, North Orchard, Blackwood Dairy and Motor Works have marked lots and signs. The school, market and surrounding districts still need buildings.

**Play solo** randomly assigns the four squads to starting areas and selects one exit for the round. At 10:00 remaining, the HUD names the active site and gives a direction and distance. All three signs are permanent landmarks. Only the selected site allows extraction, and only in the final five minutes.

Select a **Walkthrough start** and choose **Walk through the map without CPUs**. Starting at A, B or C faces you north toward that fixed exit. Starting in a district faces you along its inbound road and lets the server choose the exit. The usual clock and extraction rules apply. This setting does not affect Play solo.

| Site | Where to stand |
| --- | --- |
| A · Highway gate | Inside the yellow square beyond the gate, between the towers |
| B · Emergency helipad | On the center of the H, south of the B sign |
| C · Railway yard | In the striped square between the tracks, south of the C sign |

Stay within four units of the center. The visual markings are guides. At B the painted landing circle is wider than the extraction area.

The launcher runs [checkpoint.py](checkpoint.py) during the local build. It produces the native map, materials, anchor definitions, terrain overview and a connected waypoint graph. The browser uses reverse edges to compute routes to each target. CPUs share a route to the selected extraction zone once revealed. Desert keeps its original waypoints. The blueprint is an illustration and does not drive gameplay.

This local build runs mode 22 with an embedded server in the tab. CPUs can get stuck and their aim is approximate. Gameplay audio is disabled. Each tab runs an independent match. The existing Blackwood multiplayer prototype remains separate. Keep the generated bundle local under the original asset terms.
