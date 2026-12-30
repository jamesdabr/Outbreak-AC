# Creating survivor outfits, zombies and sprites

Edit the source files in [assets](../assets/). Start [the local launcher](../play-browser.sh) to preview changes. The same sources feed the [Docker player build](../deploy/client/Dockerfile). The local menu keeps the character previews. Players get the finished models and any registered sprites.

## Customize a Blackwood survivor

Open **Locker** in the Blackwood menu. Drag the preview or use the left and right arrow keys to inspect seams. **Hood → No hood** exposes the hairstyle. **Back** shows the slung assault rifle. **Save outfit** stores the choices in this browser. The ally outline is a local preference. Dropped weapons use the standard world texture.

The [outfit catalog](../apps/player/outfit.js) defines the controls and the code sent once per player at room load. Keep existing fields and choices in order. Each choice uses one hex digit. Adding a field, reordering choices or exceeding 16 choices requires a new version and a migration for saved looks. Adjust the [texture painter](../apps/player/skins.js) for new panels. Player coordinates use the 640 × 400 skin layout and the rifle uses 256 × 128. The [survivor builder](../tools/content/survivor.py) reads the same MD2 draw commands for the preview and the animated game model. Preserve the four head tag references in `md2.cfg`.

The existing player mesh credits Darren Pattenden and Markus Bekel. See the [personal-use terms](../packages/models/playermodels/license.txt) and [weapon attribution and noncommercial share-alike terms](../packages/models/weapons/license.txt) before distributing an export.

Run `node tests/solo/locker-smoke.cjs <player-url>` with Playwright for the saved outfit, CPU match and team change checks. The [two-browser test](../tests/online/browser.cjs) also checks the assignment of each player's outfit and rifle in both online modes.

## Add a Walker appearance

1. Create a skin such as `assets/zombies/groundskeeper.png`. Use the [Farmhand atlas](../assets/zombies/farmhand.png) as a layout reference. Its 1,254 × 1,254 RGBA image places the front and back of each body part in specific regions. A portrait or a side-view sprite will wrap incorrectly.
2. Append an entry to the `walkers` array in [infected.json](../assets/manifests/infected.json). Match the filename stem exactly.

   ```json
   {"id": "groundskeeper", "label": "Groundskeeper", "scale": [1, 1, 1], "uv": "farmhand"}
   ```

3. Restart `./play-browser.sh`. In **Blackwood → Walkthrough start → Character preview**, choose **Walker · Three angles**. Select the new name and click **Walk through the map without CPUs**. Capture the mouse and use **[** and **]** to cycle. Check seams from both sides, then test **Walker · Follow me** for movement and **Walkers · Full lineup** for scale.
4. Run the checks below and commit the PNG and manifest together. The generator builds the animated MD3, its three lower detail levels and the model list used during matches. The launcher fills its picker from the same list. No Dockerfile edit is needed.

Use a unique ID starting with a lowercase letter and up to 27 more lowercase letters, digits or underscores. Keep existing entries in order so their indices stay stable. The Screamer preview uses the second and third Walkers as escorts. The Crawler has its own animations and reuses the skin named by `crawlerSkin`.

The scale values control visual width, height and torso depth. Pick the UV mapping that matches the artwork. The project includes [Farmhand](../tools/content/farmhand.py), [civic](../tools/content/walkers/civic.py) and [industrial](../tools/content/walkers/industrial.py) layouts. Walker variants share movement, attacks and collision dimensions. Keep silhouettes close to the existing hit area.

## Add a browser sprite

1. Put a PNG such as `assets/sprites/medkit.png` in the [sprites directory](../assets/sprites/). Use lowercase letters, digits, underscores or hyphens with a lowercase `.png` extension.
2. Append the filename to [sprites.json](../assets/manifests/sprites.json). For a first entry the file would contain `["medkit.png"]`.
3. Reference `/sprites/medkit.png` from [the player UI](../apps/player/), for example with `<img src="/sprites/medkit.png" alt="Medkit">` in the appropriate HUD element. Restart the launcher and open that path at its printed address to check the file. Then check the HUD in a round.

Registration makes the image available over HTTP in both builds. The UI decides where and when to draw it. A world-space effect needs an engine texture and rendering code. For stock textures, check the [Blackwood pack list](../assets/manifests/blackwood.txt), [pack builder](../tools/content/pack.py) and [Docker build context](../deploy/client/Dockerfile.dockerignore). Keep Desert-only files in [local-extra.txt](../assets/manifests/local-extra.txt).

## Create a new enemy type

A new attack, movement style or hit area needs gameplay work. Use the [Crawler rig](../tools/content/crawler.py) and [infected simulation](../source/src/soloinfected.h) to trace an example. Coordinate model generation, [preloading](../source/src/main.cpp), [rendering](../source/src/outbreaksolo.h), [Director events](../apps/player/director.js), [engine orders](../source/src/outbreakdirector.h) and any applicable audio or HUD cues. Predator IDs have a fixed engine order. Add behavior tests and a repeatable preview before exposing a new type in normal rounds.

## Verify a content change

From the repository root, run

```sh
python3 -B -m unittest discover -s tests/solo -p '*_test.py'
./play-browser.sh --no-open
```

After the preview, stop the launcher with **Ctrl+C**. Build into a new directory and serve it over loopback.

```sh
preview=$(mktemp -d)
./deploy/build-client.sh "$preview/site"
python3 -m http.server 8080 --bind 127.0.0.1 --directory "$preview/site"
```

Inspect the [player preview](http://127.0.0.1:8080/) in both modes. Look for missing model or texture messages in the console and failed network requests. Walker data lives inside `game.data`, with paths indexed in `game.js`. Browser sprites appear under `sprites/`. Keep art sources and attribution in Git and review distribution rights before publishing. See [packaging](../deploy/README.md) for image checks.
