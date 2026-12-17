# Outbreak solo in the browser

From the repository root on macOS or Linux, run `./play-browser.sh`. You need Git, Python 3.10 or newer, and a desktop browser with WebGL and mouse capture. Use Chrome or Chromium for the first playtest.

The first launch needs internet access and can take several minutes. The script uses Emscripten 7.0.0, downloading it if needed, and builds the game locally. It caches tools and build files in `~/.cache/outbreak-browser` or under `$XDG_CACHE_HOME`. Leave Terminal open. If you want to choose the browser yourself, use `./play-browser.sh --no-open` and open the printed local address.

1. Use **Settings** to adjust sensitivity or lower the resolution.
2. Choose **Play solo**. The round starts when the map loads. Click inside the game to capture your mouse.
3. Hold **Tab** to see all four squads. You play on Red with three CPU teammates against twelve CPU opponents.
4. Press **Esc** to release the mouse. **Back to menu** discards the match. Press **Ctrl+C** in Terminal to stop the launcher.

Move with **WASD**, aim with the mouse, fire with left click, reload with **R**, jump with **Space**, and crouch with **C**. Hold **F** near a downed teammate for five seconds to revive them.

Each phase lasts five minutes. Gather supplies, follow the exit direction when the clock reaches 10:00, then enter the extraction area after it opens at 05:00. Only players who extract win. If nobody extracts, everyone loses.

This local build runs mode 22 on Desert Village (`ac_desert`) with an embedded server in the tab. CPUs use the map's existing waypoint graph. They can get stuck and their aim is approximate. Gameplay audio is disabled. Each tab runs an independent match. The existing Blackwood multiplayer prototype remains separate. Keep the generated bundle local under the original asset terms.
