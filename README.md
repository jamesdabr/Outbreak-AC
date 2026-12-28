# Outbreak

Outbreak is a browser survival and extraction game built on AssaultCube. Play a 15-minute Blackwood round against CPUs. Scavenge supplies, avoid infected and compete for seats at the final exit. The local **Online** menu tests room formation only. Locking a roster does not start a multiplayer match.

## Play Outbreak solo on macOS or Linux

Install Git, Python 3.10 or newer and a desktop browser with WebGL and mouse capture. For a fresh checkout, run

```sh
git clone --branch main https://github.com/jamesdabr/Outbreak-AC.git
cd Outbreak-AC
./play-browser.sh
```

For an existing checkout, run `./play-browser.sh` from the repository root. The first launch needs internet access to download any missing build tools and can take several minutes. Leave Terminal open. In Chrome, select **Blackwood · Three exits** and **VS CPU**. Choose **Squads** or **Rogues**, then click **Play vs CPU**. Click inside the game to take control. If Chrome is not your default browser, use `./play-browser.sh --no-open` and paste the printed local address into Chrome.

Press **Esc** to release the mouse and **Ctrl+C** in Terminal to stop the launcher.

In Squads you start with a knife alongside three CPU teammates in a field of 16. In Rogues you start alone against 31 CPUs and can form a two-person pact. Press **E** near a firearm to collect it, then use **1**, **2** or the mouse wheel to equip it. Walk over a matching gun for extra reserve ammo. **3** always selects the knife. Hold **E** to swap when full, press **G** to drop a firearm and **R** to reload. Hold **Caps Lock** for the map and **Tab** for squad and total alive counts. In Blackwood Solo, the Director sets the number of seats. Defend the exit for 60 seconds, then board before the seats fill or time runs out. Open **Settings → Director logs** to copy a previous round. See the [full controls and extraction rules](web/solo/README.md).

## Developer guide

- [Architecture](docs/ARCHITECTURE.md) and [data flow](docs/DATA_FLOW.md) explain the browser simulation and build pipeline.
- [Creating zombies and sprites](docs/CONTENT.md) covers Walker variants, new enemy behavior and HUD artwork.
- [Workflows](docs/WORKFLOWS.md) covers play, local rooms and the static player export.
- [API](docs/API.md), [storage](docs/DATABASE.md) and [configuration](docs/CONFIGURATION.md) cover the launcher and its dependencies.

For a local static export, the private Linux server image and the Render preparation checklist, see [Packaging Outbreak](deploy/README.md). The Solo launcher does not require Docker.

## What is AssaultCube?

The following sections describe the upstream game. Its multiplayer features and system requirements differ from the Outbreak browser build.

AssaultCube is a **FREE**, multiplayer, first-person shooter game, based on the
[CUBE engine](http://cubeengine.com/cube.php).

Taking place in realistic environments, with fast, arcade gameplay,
it's addictive and fun!

With efficient bandwidth usage, it's low-latency and can even run over a 56 Kbps
connection. It's tiny too, weighing in at a lightweight about 50 MB package
available for [Windows, Linux, Mac](https://assault.cubers.net/download.html).
On the correct settings, it can even run on old hardware (Pentium III and above).

![screenshot](https://user-images.githubusercontent.com/7680684/69888836-9a931d80-12b3-11ea-8123-bbf06908a96f.jpg)

## Features in a nutshell:

 * It's **FREE**.
 * Source code is available under a zlib-like open source license.
 * Low latency, it can even run across a 56 Kbps connection!
 * Lightweight size, only about 50 MB to download, plus additional maps
 average 20 KB each!
 * With the correct settings, it can run on old hardware
 (Pentium III and above).
 * Officially runs on most major systems (Windows: 2000/XP/Vista/7/8/10/11, Linux,
 macOS: 10.6+ 64-bit), and maybe even some
 [non-major ones](https://assault.cubers.net/docs/getstarted.html)?
 * Has a built in, in-game map editor to help players create their own maps and
 allows for co-operative editmode in realtime with others!
 * Features a single-player bot system.
 * Supports recording of your game by the "demo" system.
 * Contains many multiplayer game modes, including: Deathmatch, Survivor,
 Capture the Flag, Hunt the Flag, Keep the Flag, Pistol Frenzy, Last Swiss
 Standing & One-Shot One-Kill (plus team versions of these modes).
 * Comes pre-packaged with several dozen different maps!

## More info:

Most of this README was directly copied from the
[AssaultCube Homepage](https://assault.cubers.net), which should have everything
you need in relation to AssaultCube.

## Contributing:

Learn [how to become a contributor and submit your own code](CONTRIBUTING.md)

## Redistribution:

You may redistribute AssaultCube in any way the license permits, such as the
free unmodified distribution of AssaultCube's source and binaries. If you have
any doubts, you can look at the
[license](https://assault.cubers.net/docs/license.html).

