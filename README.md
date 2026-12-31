# Outbreak

Outbreak is a browser survival and extraction game built on AssaultCube. Play a 12-minute Blackwood round against CPUs or with another player online. Scavenge supplies, avoid infected and compete for seats at the final exit. [Online Squads and Rogues](docs/player-menu-and-online.md) support private invites and Quick Play.

## Play Outbreak solo on macOS or Linux

Install Git, Python 3.10 or newer and a desktop browser with WebGL and mouse capture. For a fresh checkout, run

```sh
git clone --branch main https://github.com/jamesdabr/Outbreak-AC.git
cd Outbreak-AC
./play-browser.sh
```

For an existing checkout, run `./play-browser.sh` from the repository root. The first launch needs internet access to download any missing build tools and can take several minutes. Leave Terminal open. In Chrome, select **Blackwood · Three exits** and **VS CPU**. Choose **Squads** or **Rogues**, then click **Play vs CPU**. Click inside the game to take control. If Chrome is not your default browser, use `./play-browser.sh --no-open` and paste the printed local address into Chrome.

Press **Esc** to release the mouse and **Ctrl+C** in Terminal to stop the launcher.

In **Match briefing**, expand **Blackwood · Dense** to choose a starting district, building density and town seed. For the shortest route to the new repair bays, pick **Motor Works · SE** and **Play vs CPU**. Take the outside stairs up to the garage roof and cross the bridge into dispatch. Try **Blackwood Dairy · SW** for the hayloft or **North Orchard · NE** for the farmhouse and packing line. Cedar Heights remains the default. Online matches share Dense on seed 173.

In Squads you start with a knife alongside three CPU teammates in a field of 16. In Rogues you start alone against 31 CPUs and can form a two-person pact. Press **E** near a firearm to collect it, then use **1**, **2** or the mouse wheel to equip it. Walk over a matching gun for extra reserve ammo. **3** always selects the knife. Hold **E** to swap when full, press **G** to drop a firearm and **R** to reload. Hold **Caps Lock** for the map and **Tab** for squad and total alive counts. In Blackwood Solo, the Director sets the number of seats. Defend the exit for 60 seconds, then board before the seats fill or time runs out. Open **Settings → Director logs** to copy a previous round. See the [full controls and extraction rules](web/solo/README.md).

## Play online locally

The website and multiplayer server run in one container. Run `docker compose up --build` and open [the player menu](http://127.0.0.1:10000/) in two browser windows. Choose **Squads** or **Rogues**, select **Play online** and share a private link for 2–16 people or select **Quick Play** in both windows. In a private room, guests ready up and the host starts the match. Squads fills teams of four in join order. In Rogues you start independently. Stop with `docker compose down`. The separate debug launcher keeps its local roster prototype.

## Developer guide

- [Repository inventory and archive](docs/REFACTOR_INVENTORY.md) lists build inputs, retired files and recovery commands.
- [Architecture](docs/ARCHITECTURE.md) and [data flow](docs/DATA_FLOW.md) explain the browser simulation and build pipeline.
- [Creating zombies and sprites](docs/CONTENT.md) covers Walker variants, new enemy behavior and HUD artwork.
- [Designing Blackwood](docs/blackwood-map-design.md) covers town development order and how to plan buildings, streets and encounters with infected and rival players.
- [Workflows](docs/WORKFLOWS.md) covers play, local rooms and the static player export.
- [API](docs/API.md), [storage](docs/DATABASE.md) and [configuration](docs/CONFIGURATION.md) cover the launcher and its dependencies.

For the single-service Render deployment, optional split containers and static exports, see [Packaging Outbreak](deploy/README.md). The Solo launcher does not require Docker.

## Upstream code and assets

Outbreak builds on [AssaultCube](https://assault.cubers.net) and the Cube engine. This repository targets the browser game and a Linux test server. The [pre-cleanup revision](https://github.com/jamesdabr/Outbreak-AC/tree/77e72d9a2732163136f6d2108bf6a5aa5d72fec2) preserves the upstream desktop installers and projects.

See the [source credits](source/README.txt), [engine license](source/README_CUBEENGINE.txt), [package copyrights](docs/package_copyrights.txt) and [upstream license](https://assault.cubers.net/docs/license.html) for attribution and redistribution terms. The [packaging guide](deploy/README.md) covers release checks for Outbreak.

[Contributing to the upstream project](CONTRIBUTING.md)
