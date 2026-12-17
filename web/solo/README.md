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

Choose **View all three sites** to open the [site plan](checkpoint.svg). The west and east districts each connect to the highway by a northern dirt trail and a southern paved road. The playable area spans 536 × 176 units at its widest points on a 1,024 × 1,024 grid. The rest of the world remains closed.

**Play solo** randomly assigns the four squads to starting areas and selects one exit for the round. At 10:00 remaining, the HUD names the active site and gives a direction and distance. All three signs are permanent landmarks. Only the selected site allows extraction, and only in the final five minutes.

**Walkthrough start** lets you pick the destination for **Walk through the map without CPUs**. It affects only the walkthrough. Start facing north, click the game and move forward. The match clock and extraction rules still apply.

| Site | Where to stand |
| --- | --- |
| A · Highway gate | Inside the yellow square beyond the gate, between the towers |
| B · Emergency helipad | On the center of the H, south of the B sign |
| C · Railway yard | In the striped square between the tracks, south of the C sign |

Stay within four units of the center. The visual markings are guides. At B the painted landing circle is wider than the extraction area.

The launcher runs [checkpoint.py](checkpoint.py) during the local build. It produces the native map, materials, anchor definitions and a connected waypoint graph. Desert keeps its original waypoints. The blueprint is an illustration and does not drive gameplay.

This local build runs mode 22 with an embedded server in the tab. CPUs can get stuck and their aim is approximate. Gameplay audio is disabled. Each tab runs an independent match. The existing Blackwood multiplayer prototype remains separate. Keep the generated bundle local under the original asset terms.
