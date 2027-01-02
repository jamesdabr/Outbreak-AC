# Outbreak solo in the browser

From the repository root on macOS or Linux, run `./play-browser.sh`. You need Git, Python 3.10 or newer, and a desktop browser with WebGL and mouse capture. Use Chrome or Chromium for the first playtest.

The first launch needs internet access and can take several minutes. The script uses Emscripten 7.0.0, downloading it if needed, and builds the game locally. It caches tools and build files in `~/.cache/outbreak-browser` or under `$XDG_CACHE_HOME`. Leave Terminal open. If you want to choose the browser yourself, use `./play-browser.sh --no-open` and open the printed local address.

1. Select **Blackwood · Three exits** or **Desert Village**. On Blackwood, select **Squads** (default) or **Rogues**. Use **Settings** to adjust sensitivity or lower the resolution.
2. Choose **Play vs CPU**. The round starts when the map loads. Click inside the game to capture your mouse.
3. Hold **Tab** to see your group alive | total alive. Squads starts at **4 | 16** with you on Red and three CPU teammates. Rogues starts at **1 | 32**. Downed players still count. Players waiting to redeploy rejoin the count when they return.
4. Press **Esc** to release the mouse. **Back to menu** discards the match. Press **Ctrl+C** in Terminal to stop the launcher.

Move with **WASD**, aim with the mouse, fire with left click, reload with **R** and jump with **Space**. Tap **C** to crouch and tap it again to stand. Releasing the mouse with **Esc** clears crouch. Hold **F** near a downed teammate for three seconds to revive them.

Each phase lasts four minutes. During Gather, scavenge for equipment. During Make the run, hold **Caps Lock** to scout the remaining options. In the final four minutes, reach the confirmed exit and defend it to open boarding.

## Playing on an iPhone

Open the updated game in Safari and turn the phone sideways for the largest view. Touch controls come on automatically. **Settings** lets you adjust aim sensitivity and switch from the default 960 × 540 to 1280 × 720.

- Drag with your left thumb to move. Swipe on the right to aim. Hold **Fire** and drag to keep aiming while shooting.
- Tap **Use** to pick up a gun, then tap its slot to equip it. Hold **Use** to swap guns or operate a mission device. Hold **Revive** beside a downed teammate. Tap **Break** repeatedly if pinned.
- Tap **Jump**, **Reload**, or **Crouch**. Tap **Crouch** again to stand. **Scope** toggles zoom with a sniper rifle.
- Tap the minimap for tasks or the clock for standings. Tap again to close. The upper-left menu lets you drop a gun or leave the round. The match keeps running while the menu is open.

### Trying a local build over Wi-Fi

The desktop launcher only listens on the computer itself. To play against CPUs on the same trusted Wi-Fi network, run these commands from the repository root on your computer. Replace the example IP address with the computer's Wi-Fi address.

```sh
work=$(mktemp -d)
bash web/solo/compile.sh "$work/build" player
python3 -B -m web.solo.export_site "$work/build" "$work/site"
python3 -m http.server 8000 --bind 192.168.1.25 --directory "$work/site"
```

Open `http://192.168.1.25:8000/` in Safari using the same address. Other devices on that network can also access the exported game. Press **Ctrl+C** on the computer when done. Online play requires a host with the match service.

## Choosing a district in Blackwood

Expand **Blackwood · Dense** in Match briefing. Choose **Starting district vs CPU**, then **Play vs CPU**. Squads starts your team at the selected district pad. Rogues uses the nearest independent pad. Cedar Heights is the default. Online rooms share the Dense layout on seed 173 and use their own spawn assignments.

On the standard layout, try these routes.

- **Motor Works · SE** starts you southeast of the blue dispatch office. Take the stair or the turning vehicle ramp to the middle deck and cross the bridge into dispatch. Both the stair and ramp continue to the exposed roof. You can also cut through the lift bays at ground level and follow the service road to Rail Yard.
- **Blackwood Dairy · SW** has a red barn with an interior stair and an outside loading stair. Cross the milking hall, then take the logging trail through the saw shed toward Helipad.
- **North Orchard · NE** has a farmhouse west of spawn, with a packing line beside the harvest tracks. Follow the road west to the north campus. The classroom wing and hospital face the courtyard across from the existing school and clinic.
- **Cedar Heights · NW** has a three-story clinic, a garage across the skybridge and two apartment blocks. Look northwest for the shorter brick apartments on seed 173.
- **Market Square** lies south of the exits. Cut through the diner kitchen into the delivery court or take the private stair to search the flat. The townhouses near the highway have a rear exit and an upstairs study.

The browser game includes four seeds at three densities. The local launcher accepts custom seeds from 0 to 999999 and offers a quiet walkthrough. Hold **Caps Lock** to see the streets in a match. Press **Esc** and choose **Back to menu** to compare layouts.

The district selector follows the chosen neighborhood across seeds. Its compass direction updates when the map loads. Buildings, approaches, supplies and squad starts move together. The local generator can assign the four starting districts to the corners in 24 ways.

| Seed | Northwest | Northeast | Southwest | Southeast |
| --- | --- | --- | --- | --- |
| 173 | Cedar Heights | North Orchard | Blackwood Dairy | Motor Works |
| 421 | North Orchard | Cedar Heights | Motor Works | Blackwood Dairy |
| 934 | Motor Works | Blackwood Dairy | Cedar Heights | North Orchard |
| 92356 | Blackwood Dairy | Motor Works | North Orchard | Cedar Heights |

| Density on seed 173 | Mapped buildings | Skybridges | Map covered |
| --- | ---: | ---: | ---: |
| Open | 61 | 2 | 11.2% |
| Mixed | 80 | 3 | 13.6% |
| Dense | 98 | 4 | 15.6% |

Coverage counts ground footprints on the full 1,024 × 1,024 map. It includes the two walk-through freight cars and the inspection booth. It excludes setbacks, bridges, exterior stairs and loose props. A seed holds the main crossings and starter buildings steady while density fills extra lots. **New town** varies district neighbors, cross-town roads, junctions, storefronts, upper rooms and bridge spans. The central highway, task sites and extraction centers stay in place. The [previous crowd tests](../../tests/outbreak/blackwood-density/README.md) used an earlier map.

## Blackwood Rogues

Select **Blackwood · Three exits → Rogues → Play vs CPU**. You start in your chosen district. The other 31 independent survivors start at separate, randomly assigned locations. Everyone competes for their own extraction seat. You can play the entire round alone.

- Face a willing, unpaired survivor within 32 map units and press **T** when the pact prompt appears. There must be a clear line of sight. Aggressive CPUs refuse, and recent enemies stay hostile for at least a minute. Some CPUs also form pairs with one another.
- A pact has room for two. Your partner gets a marker, can follow you, shares recon intel and can attempt a rescue. A CPU partner can cover you when wounded or fall back toward you if you have a loaded gun. Hold **F** beside your downed partner for three seconds to revive them. A CPU may wait for danger to pass.
- Friendly fire deals damage. The first hit that hurts your partner breaks the pact, even if accidental. You cannot pair with that survivor again this round. Both survivors can find other partners. Permanent elimination or boarding also ends the pact.
- Until **04:00 remaining**, you have unlimited returns, even when alone or when both partners die. A standing partner gives you a chance to be revived. Without one, you go straight to the return queue. Wait 20 seconds in Gather or 30 seconds in Make the Run. A pact survives these returns.
- At **04:00**, outstanding returns complete. From then on, partners can still revive each other, but death is permanent. The Director counts a pact as one group for capacity. Each person still needs to board separately. Your score and result are individual.

**Settings → Director logs** marks these rounds **Rogues** and records pact events in the round review and survivor histories. The squad reputation and betrayal rules below apply only to Squads.

## Blackwood hit feedback and points

Third-person shots aim at the nearest survivor or infected under the crosshair. The shot still travels from your character, so low cover can block it. For the pistol and assault rifle, a settled shot while stationary has no random spread. Movement, jumping and rapid fire widen the spread around the aiming dot. Each shot samples a direction within that area. The four small marks close as your aim settles. Crouching on the ground reduces spread by 20%. Recoil still applies. The sniper keeps its scope settling time and the shotgun keeps its pellet pattern. The game uses simple body and head shapes, so the edges of an animated model can differ from the hit area.

A pale X confirms a hit. A larger orange-red X confirms a headshot. Your firearm headshots deal double damage to infected. Against survivors, your pistol and assault rifle deal double damage on a headshot and the sniper deals triple damage.

| Infected | HP | Combat behavior |
| --- | ---: | --- |
| Walker | 54 | Speeds up when injured and climbs low cover during a chase |
| Crawler | 35 | Grabs an ankle for 10 damage and halves speed for up to two seconds |
| Stalker | 120 | Flanks isolated survivors, crouches for 0.9 seconds and pounces in a committed direction |
| Screamer | 160 | Alternates between rallying nearby infected and spitting acid. A throat hit, headshot or hit for at least 30 damage interrupts the windup |
| Brute | 350 | Takes 25% less frontal firearm body damage, rounded down |
| Apex | 1,200 | Calls in nearby infected, knocks survivors back for 40 damage within nine units and speeds up after a slam |

**High ground buys time.** A Walker takes 0.9 seconds to pull itself up each ledge on a crate stack or truck. At steep banks, watch the side paths. Walkers can circle to a lower step and climb toward you. Stand too close to the edge and they can swipe your feet from below. Keep a way down open.

**Breaking free.** Dodge sideways when the Stalker crouches. If pinned, tap **E four times** to escape early. The pin lasts up to four seconds. CPUs struggle automatically. Killing either attacker frees the victim. After release, you have 3.5 seconds of protection from another pin or ankle grab. You can still take damage.

**Watch the ground.** A Walker that survives a firearm hit to the legs has a 35% chance of becoming a Crawler if there is room under the phase cap. It keeps at most 35 HP. A Screamer locks onto your position during its windup. Leave the green pool to avoid a 35% slowdown and six damage per second. Pools last 4.2 seconds. Only the strongest movement restriction applies.

**Brute in regular rounds.** Listen for heavy steps and a roar. From 5–20 units away the Brute lowers a shoulder for 1.15 seconds, then charges in a straight line. Sidestep after it commits. A miss or obstacle leaves it staggered for 2.3 seconds. Up close it raises both fists for a 0.7-second slam. A charge impact or slam knocks back visible survivors within six units and deals 28 damage before armour. Its frontal protection and 350 HP stay the same.

Hits make infected recoil briefly and spray blood. Nearby firearm hits leave a mark that follows the animated mesh. Scoped shots can leave marks at range. A fatal firearm shot through the head triggers a burst of fragments. Other kills use the collapse animation. Distant CPU fights skip these effects beyond 60 units.

Hold **Tab** for your points, infected kills and revives alongside the alive counts. The results screen breaks down your score. **Settings → Director logs → Round review** includes the individual scores. Extraction still decides victory. Everyone keeps earned points. The highest-scoring escapees share MVP. Squads with an escape rank by all their members’ combined points.

| Category | First playtest rules |
| --- | --- |
| Survival | 10 per full active minute. Be active at the end of Gather for 50 and Make the Run for 100. Earn another 150 for reaching the latter milestone without dying. Escape without being downed for 100 and earn another 100 for escaping without dying in Rogues or while still part of your original squad in Squads. |
| Infected | Walker or Crawler 5, Stalker 25, Screamer 35, Brute 50, Apex 200. Each other player who damaged a slain predator gets 15 once. Fatal headshots are counted separately with no extra points. |
| Teamwork | 100 per teammate revived, limited to once per rescuer and recipient per minute. In Squads, each teammate who escapes earns you 100. A full squad escape earns each member another 300. |
| PvP | 75 for downing an opponent and 50 for an opponent's death credited to you. Friendly fire and self-damage earn nothing. |
| Objective | 100 for entering the confirmed defense area once. Earn 5 per full second defending before boarding opens, up to 60 seconds across all visits. |
| Extraction | 1,000 for escaping. |

## Blackwood graphics and diagnostics

Open **Settings → Show Blackwood FPS and frame time** for a live meter. It refreshes about twice per second and shows average FPS, mean frame time and the slowest frame in that window. The target is 60 FPS, or about 16.7 ms per frame. **High resolution** renders Blackwood at 1280 × 720. Turning it off selects 960 × 540. The canvas scales to fit the browser in both modes.

Solo saves the last five VS CPU rounds in this browser, even with the meter off. After a match or a return to the menu, open **Settings → Director logs**, select the round, choose **Graphics performance** and press **Copy log**. The complete report includes the same section. The live site and a local build each have their own history. Walkthroughs have the live meter only.

For a horde test, compare looking at the crowd with looking away from the same spot. The report groups frames by how many infected the renderer submitted and lists simulation/audio and character time separately. Slow samples distinguish new spawns from redirects of existing infected. An offer can be rejected before placement.

In both Squads and Rogues, the report breaks down the Director's work into population and route checks, spawn search, wave planning, placement and the report callback (including HUD and history updates). These times are part of simulation/audio. The search average includes frames that found no legal spawn sites. The separate count of frames with offers includes only successful searches. When several updates happen before a frame, the report adds their costs together.

Squads resolves the Director's requests in the current update. Patrols ask for only as many candidates as they can use. Ranked attacks still consider all eligible approaches. A roaming horde stops searching once a district has a viable crossing. Overlapping requests respect the original ownership order and each placement still checks current visibility and occupancy. Offer counts can fall even when the exact same infected spawn.

With Playwright installed, run `node tests/solo/squads-profile.cjs '<local-player-url>/#town/173/dense' 90` against a local player export. The optional duration is in simulated seconds. The script leaves the player stationary, starts measuring at the first eligible wave and reports browser frame intervals separately from simulation and spawn-search CPU time. Set `CHROMIUM_PATH` to select a browser executable. Use `SOFTWARE_GL=1` for software rendering on hosts without a GPU. Use `LOW_RES=1` to test the built-in 960 × 540 setting.

Set `FRAME_TRACE=/tmp/squads.json` to save each measured interval, including the rendering stages, visible model submissions, wave searches and time between frames. The gap starts when the engine reports its graphics counters. It includes the tail of the callback, browser scheduling and possible driver waits. The callback tail is a subset of the gap. Neither measure isolates GPU execution. The terrain vertex counter now includes the town mesh, so older logs undercount this work.

Compare runs on the same device, renderer and town. Set `DIRECTOR_SEED` to the same unsigned 32-bit integer in each run to repeat the Director’s starting seed. The browser clock still varies, so compare crowd sizes and repeat runs in alternating order.

For a repeatable check, stand still near a pickup for a few seconds, look straight ahead, tilt down partway, then look nearly straight down. Repeat while running or during a horde. The report compares those views and records the slowest intervals from up to twelve distinct seconds. Each sample includes the district, camera coordinates and angles, infected count, terrain work, model count and an estimate of the model near the center of the view. A nearby model alone cannot establish the cause of a stall.

The graphics report counts infected at full, medium, low and distant detail after visibility checks. Compare those counts with the total active population during extraction. The standard Walker detail thresholds are 20, 50 and 100 world units. Looping poses sample at 30, 15 and 8 Hz beyond those distances. Movement updates every simulation step.

In Squads, infected using the same model, skin and detail share draws. At 40 or more submitted infected, peripheral Walkers and Crawlers switch detail at 20, 32 and 64 units. Their looping poses sample at 24, 12 and 8 Hz, or 6 Hz for distant idle loops. Normal detail returns after the count stays below 28 for a quarter second. Aimed targets retain their usual detail. Predators keep their one-tier advantage. Close infected, the Apex, attacks, recoveries, hit reactions, collapses and scoped views keep full detail. No infected are removed to meet a rendering budget.

To check a staged player locally, run `node tests/solo/crowd-smoke.cjs <player-url> squads` with Playwright and Chromium available. Repeat with `rogues` for the original rendering path. This uses controlled online snapshots. Run `node tests/solo/decal-smoke.cjs <player-url> squads` for ground blood effects in Solo combat.

Frame intervals include browser scheduling and presentation delays. The p95 and p99 values show the times within which 95% and 99% of frames completed, rounded to milliseconds. The CPU timings cover simulation and audio, visibility checks, terrain and sky, props, the aiming ray, characters, items, effects and HUD. They include any time waiting for the graphics driver. GPU execution is not measured directly. Hidden-tab gaps are excluded.

## Command radio, gunfire and music

Blackwood Solo uses eighteen prerecorded, synthetic Command transmissions. Four calls cover the mid-round objectives, early intel and two supply caches. At 12:00, 08:00, 06:00 and 04:00 remaining, the operator reports the same extraction information shown on the map. The first defense, boarding, one-minute warning and last ten seconds also have calls. Music drops while Command speaks. **Settings → Radio volume** controls both the voice and the emergency siren. Set it to zero to keep just the captions.

The recordings in `radio/` were synthesized offline using Kokoro v1.0 with a blend of the generic am_fenrir and am_onyx voices, then filtered and mixed with generated static and switch clicks. Playback requires no speech service or model download.

**Settings → Gunfire volume** controls gunshots and grenade sounds independently of music. Your shots play in the center. Nearby CPU shots pan with your facing direction and fade with distance, reaching silence at 120 map units. The browser remembers both volume settings.

In the local launcher, open **Settings → Preview soundtrack** and choose any of the twelve tracks. The menu theme begins on your first click or key press. Set **Music volume** to zero for silence. The browser saves that setting separately from Predator encounter sounds.

The score follows your survivor in Blackwood Solo. Nearby active Walkers bring in a heartbeat. Six or more within 46 units trigger the horde rhythm. A Predator within 55 units takes priority, with a brief silence before the Apex. The extraction area has its own theme. Elimination plays a final heartbeat once, while successful extraction fades the score out.

In Squads, **Dead Run** plays once when the Director commits a nearby horde or overrun. For a roaming pack, listeners within 96 units of its planned crossing hear the warning at launch. Other survivors can hear it as the pack approaches. Each survivor has a 30-second warning cooldown. Radio calls lower the music volume, and the Apex and round outcomes take priority.

The launcher serves the included Ogg files directly. The original ten-second **Dead Run** cue was created with Sound and mastered for the game as `score/surge.ogg`. The other eleven tracks come from [render.cjs](../../apps/player/score/render.cjs). Regeneration of those arrangements is optional and uses Node and FFmpeg with libvorbis via `node apps/player/score/render.cjs`.

## Optional tasks during Make the Run

At **08:00 remaining**, hold **Caps Lock** to compare two routes. The map estimates the walking distance in map units from your current position. It follows the navigation grid through roads and doors. Crowds, combat and your exact path can change the trip. Nearby markers also appear on the minimap.

**If you have a weapon**, try recon and move early toward one of the two remaining sites. **If you need gear**, head to the shared cache on the opposite side of town. Its siren can pull idle Walkers away from the pickup area. After the public update, decide whether to risk a last resupply at the abandoned site.

| Marker | Time remaining | What to do |
| --- | --- | --- |
| **R · Recon** | 08:00–06:00 | Hold **E** inside the blue ring for five seconds. Finish before 06:00 to rule out one exit immediately for your squad or current pact. Other groups can use the same radio. Only the finder keeps the intel after a pact splits. |
| **+ · Supplies** | Marked at 08:00, open 07:30–06:00 | Reach the cache and use normal pickup controls. Stocks are shared. |
| **! · Siren** | 08:00–04:00 | Hold **E** inside the orange ring for three seconds, then move away. Idle Walkers within 120 units investigate for up to 45 seconds. They can still spot you. The alarm needs another 45 seconds to recharge. |
| **+ · Salvage** | 05:45–04:15 | Pick up supplies at the eliminated exit. Check your distance back to the remaining sites before committing. |

Both caches contain one pistol, rifle, sniper rifle, grenade, health pack and vest. Each item can be claimed once. The Director chooses the first cache using surviving groups’ positions. Recon always sits across town from the cache and siren. Local games rotate each objective through all four districts over four rounds, shared across Squads and Rogues. See the [spawn distances and route examples](../../docs/blackwood-midgame.md).

Release **E** or leave the ring to cancel a hold. Combat, weapon actions, incapacitation or a grab can interrupt it. CPU squad leaders can take detours for intel, loot and diversions. Your teammates follow your lead while you are standing. Skipping every task leaves the final exit, seats and defense requirements unchanged. At 04:00 the siren shuts off and the task markers clear.

After a round, open **Settings → Director logs → Make the Run** to review locations, claims, cache expiry, recon completions and Walker redirects. One Walker may respond more than once if it loses its target.

## Blackwood Solo extraction

| Time remaining | Exit information |
|---|---|
| 12:00–08:00 | No active site is marked. |
| 08:00 | The map marks all three possible sites. |
| On completing recon | Your group sees two remaining sites immediately. |
| 06:00 | Everyone sees the same two remaining sites. |
| 04:00 | The final site is confirmed and the directional marker appears. Redeployments close. |

At 04:00 remaining, pending returns complete first. The Director then counts survivors and groups (squads, independent survivors or pacts), including downed players who can still be revived. The seat count stays fixed until the round ends. These are the starting playtest values.

| Groups left | Share of survivors | Example |
| --- | --- | --- |
| 4 or more | Half | 8 seats for 16 or 16 seats for 32 |
| 3 | 60% | 6 seats for 9 |
| 2 | Two-thirds | 4 seats for 6 |
| 1 | Everyone | 3 seats for 3 |

Round up to a whole seat, with at least two seats when multiple squads remain. Seats are shared across teams. Defend the area within 32 map units of the marked exit for 60 seconds. Any standing survivor counts, including a rival. Multiple defenders do not speed up the clock. Leaving the area empty pauses progress immediately. After ten empty seconds the group loses one second of progress per additional second away. Once boarding opens it stays open.

Orange flares mark the pickup point. You can defend from anywhere in the wider area shown on both maps. The HUD counts down the distance to the edge, then shows **On site** or **At edge** in the outer four units. Move between cover while someone holds the area. At Highway Gate, use the truck or stacked crates. At the Helipad, shoot over the low walls and step behind a triage screen to reload. At Rail Yard, use the freight stacks to break sight along the platform and watch the gaps between coaches.

When the flares turn green and the HUD says **Board now**, the distance switches to the pickup point. Get within **4 map units** of its center to take a seat. Simultaneous arrivals are processed in server slot order. Extracted survivors win individually. The round ends when the seats fill, nobody is left standing, or time expires. If nobody extracts, everyone loses.

The Director groups survivors on the approach within 80 units across district boundaries. Only standing defenders within 32 units count toward a new exit wave. The Director can send one push in the first six seconds of each stage of the hold. Each comes from a single navigable approach, changing direction when another route is available. An empty site pauses new pushes. Gunfire, a new arrival or losing and regaining progress cannot repeat an accepted push.

| Hold remaining | Target for one defender | Target for four defenders |
| --- | ---: | ---: |
| 60 seconds | 6 | 12 |
| 40 seconds | 9 | 15 |
| 20 seconds | 12 | 18 |

Each additional defender adds two to the common infected target, up to 24. Walkers and Crawlers already within 60 units, including idle or stalled groups, and infected closing on the approach count toward it. A full crowd can skip a push. The target limits new orders. Infected already in play can still arrive from elsewhere, hear shots, pursue survivors and attack during boarding. Special infected retain their separate limits. The Director can send a Stalker ahead of a lone runner, or pair a Brute and Screamer against a squad.

**Expect one Apex during the defense in both Squads and Rogues.** Once a standing survivor starts defending, the Director looks for a hidden approach with enough headroom for the Apex along the entire route. A crowded courtyard can cancel the common wave and still draw the Apex. If the engine rejects a placement, the Director tries again while the defense is active, including between pushes. It stops trying once boarding opens. Killing the Apex keeps it out for the rest of the round.

## Blackwood map and match review

Hold **Caps Lock** for the full map. Both maps keep north at the top. The white arrow and pale cone show which way you face. The minimap lists your compass direction and district below the roads. The full map labels districts and shows the exit candidates you know about. Once Command confirms the exit, a green letter and arrow point toward it whenever it lies outside the minimap.

An orange ring marks the last place you heard an opponent fire. Both maps use the gunfire audio radius of **less than 120 map units** from your player, including diagonally. The ring disappears after four seconds or when you move out of range, whichever happens first. Walking closer cannot reveal an earlier distant shot. Muting the audio leaves the same distance rule in effect.

Match the numbers beside squad names to the minimap and in-world badges. Markers fade behind cover. Edge arrows point toward teammates outside your view. A coral cross and distance in map units appear for a downed teammate. Returning teammates show a countdown in the list until they redeploy.

Each round assigns one squad each of four approaches to combat and movement. Aggressive and opportunistic CPUs can investigate gunfire, cautious squads tend to avoid it, and objective-focused squads prioritize the route. CPUs remember rival shots within 120 units for four seconds and need line of sight to shoot. Your CPU teammates follow you when you are standing, with room to scavenge, fight and revive.

With Playwright and Chromium available, run `node tests/solo/map-smoke.cjs <player-url>` to check the HUD with controlled positions, headings, task routes, exit announcements and gunfire.

Open **Settings → Director logs** from the menu, choose a round and select the complete report, round review, Director decisions or an individual survivor before pressing **Copy log**. The round review shows squad tactics, damage, finishes, revives, redeployments, extraction, horde contacts and visible frame intervals. Compare attack attempts with hits and HP lost to see whether zombies reached players.

Full-round totals are retained while detailed history is bounded. The report keeps the latest 80 entries per survivor, 100 detailed waves and up to 260,000 characters of recent Director decisions. The browser keeps up to five rounds locally, including interrupted matches. A crash can lose the last few seconds. Use the same browser profile and launcher address. The launcher prefers port 54614. If it is busy, the temporary address has separate history.

The Director counts a common infected once when it has a target within 36 units of travel or is closing on a survivor’s vicinity along a route of up to 48 units. It records approaching wave members separately so the next scan can allow for reinforcements still on the way. Stalled infected and long detours do not satisfy the pressure target. An idle Walker or Crawler needs a route of at most 42 units to be redirected. The global ceiling still includes distant and idle infected. An unseen, disengaged infected can be retired after ten seconds more than 130 units from every living survivor. Stale positions block removal.

### Noise and hordes

The Director listens for shots within 60 units of a standing survivor. It considers both volume over the last 15 seconds and the length of the current exchange. The stronger response wins. A gap over three seconds starts a new exchange. Noise fades between three and nine seconds of quiet. Moving clear of the shooting also ends the local escalation. A higher tier can interrupt recovery.

| Shots in the exchange | Sustained fire | Response | Common infected target |
|---|---|---|---|
| 0–5 | Under 5 seconds | Patrol and local investigation | 24–40 |
| 6–15 | 5 seconds | Investigate | 32–48 |
| 16–30 | — | Reinforce | 72–100 |
| 31–60 | 10 seconds | Horde | 72–100 |
| 61–100 | 20 seconds | Large horde | 120–180 |
| Same large horde trigger | Multiple squads firing | Major engagement | 180–260 |
| 101+ | 30 seconds | Overrun | 280–400 |

Periodic hordes aim for 72–100. A seeded surprise can escalate a firefight during Make the run. The Director chooses an open escape direction on the navigation grid and keeps that lane out of the new wave. It aims for 60% of assignments along the main approach, 25% on one flank and 15% on the other. If an approach lacks safe sites, the other attack lanes can take more. Existing infected can still cross the escape lane.

**Roaming hordes in Squads** use an independent timer, even if nobody shoots. The first crossing becomes eligible 60–90 seconds into the round. Each accepted pack schedules the next attempt 65–90 seconds later. The Director rotates through occupied districts, favors routes past available loot and can cut across the approach to the publicly confirmed exit. It stops starting crossings when boarding opens.

| Phase | Target Walkers per roaming pack |
| --- | ---: |
| Gather | 20 |
| Make the run | 24 |
| Attempt to exit | 28 |

The Director needs at least eight hidden, connected candidate sites clustered together. It looks 105–170 units from the selected survivor and keeps every spawn at least 105 units from all survivors. The engine rechecks each placement. Rejected attempts leave the timer due. These packs share the usual scan budget, population ceiling and exit reserve.

Each pack follows a fixed crossing and destination for up to 90 seconds. Sightings, shots, wounds and sirens can divert individual Walkers. You can leave the route, break line of sight or lure them away. In **Director decisions**, look for `ROAMING HORDE` to see the route, reason and number of accepted Walkers.

One pass can request up to 64 new infected and 64 redirects. The Director reserves up to 24 common slots for extraction starting at 04:30 remaining. The engine validates hidden sites, clearance and routes. Partially filled district waves can continue for up to 30 seconds. Exit pushes end after their first accepted batch. Available routes and the 1,536 common slots can leave a wave below target. The Director considers ammunition, health, armour, return eligibility, movement, nearby supplies and PvP when adjusting routine patrols.

**Reading a horde report.** Under **Settings → Director logs → Round review**, the first approach is the first sampled threat within 30 units or an earlier hit. Pursuit adds up consecutive samples of close pressure. Peak counts assigned infected within 15 units. A survivor moving at least 35 units after an approach counts as displaced. The CPU retreat count identifies displaced bots that actually chose to withdraw. Movement alone cannot establish why someone moved.

A possible PvP break means the survivor exchanged damage with a rival within four seconds before the approach, moved at least 35 units and then spent six seconds without PvP damage. A clean escape requires displacement, four seconds clear of that wave and no damage during withdrawal. The report counts firearm rounds against the nearest wave applying pressure. Death, redeployment and slot reuse cannot contribute teleport distance to a retreat.

### Match pacing

The Director counts everyone still in contention, including downed players and those waiting to return. Each unpaired Rogue is a separate group. **Match pacing** in the round review records changes in pressure and the exit scenario.

- CPU leaders initially favor separate supply hubs. If squads disappear early, leaders favor separate routes again, skip optional gunfire investigations and avoid starting some fights. They can still defend themselves.
- Routine patrols ease after early losses and around an unarmed player for up to 20 seconds after return. Heavy gunfire and Screamer calls can still bring a horde. Quiet patrols can grow when many survivors remain late in Make the run.
- When only one squad or survivor remains before extraction, the Director can increase routine pressure if their supplies and health allow it. The exit stays hidden until the scheduled reveal. No survival count is guaranteed.

### Infected tactics in Blackwood

The Director favors Stalkers against isolated runners, Screamers against stationary survivors and Brutes against clustered squads after Gather. It can direct the first approach. Each infected then tracks survivors independently. From the start of the round, the Director reserves one of the three Predator slots for the Apex.

Crawlers share the 1,536 common slots with Walkers. The Director aims for about 5%, 10% and 15% Crawlers across the three phases, favoring hidden sites ahead of moving survivors. The engine caps them at 20, 40 and 56 respectively. Only three Predators can be active in total. Check **Settings → Director logs** for movement restrictions, conversions, interrupts and how many infected responded to calls.

### Squad decisions and rivalries in Squads

You lead Red while standing and trusted. When following you outside combat, CPUs aim for positions 10–18 units away and step aside at close range. You can walk through your squadmates and a current Rogue pact partner. They can still take friendly fire. CPU squads select a standing leader, assign support to a healthy teammate, choose a rear guard by weapon and let the scout range ahead. Leaders can briefly wait for separated teammates. When someone falls, one CPU can approach to revive and others cover. A dangerous approach can be abandoned. Infected favor nearby standing targets for the first seven seconds after a down. A downed player can still be finished.

**Cover and retreat.** CPUs prioritize attackers closing on wounded teammates and rescuers. They can split fire between nearby threats or focus on an immediate threat together. A wounded CPU in open space can steer toward an armed teammate while moving away from Walkers. At close range or between packs, escape takes priority. Overwhelmed CPUs look for a reachable point 35–60 units away. Retreat duration varies by personality. CPUs can fire while retreating, skip optional loot and offensive flanks, then regroup for up to four seconds. Boarding takes priority.

**Rescue safety.** Once a revive starts, a CPU may continue if another armed teammate has a clear shot at a lone Walker. With 4.5 seconds or less before bleed-out, the helper can risk a survivable hit with an armed teammate nearby. Aggressive and Objective helpers accept more risk than Cautious and Opportunistic ones. Recent hostile fire over the body, special attacks, crowds or acid can still interrupt aid. CPU shooters hold fire when a standing squadmate blocks the intended shot and try to step sideways. Weapon spread can still cause friendly fire. Human revive controls are unchanged.

**Squad trust.** One friendly down makes CPUs wary for 20 seconds. Another within a minute, or a first attributed friendly death, causes a minute of distrust. CPUs avoid the aggressor and choose another leader when possible. A revive clears death attribution while the squad still remembers the incident. Trust changes appear in the round review.

**Scavenging after a return.** CPUs start each life with a knife. When both firearm slots have no usable ammunition, a CPU can temporarily leave formation to reach a gun up to 300 map units away. That limit falls to 65 when fleeing and 20 during extraction. CPUs stay on objective inside the defense area and during boarding. Nearby first aid can take priority at critical health. The CPU favors caches its squadmates are leaving free and skips a cache for 15 seconds after seven seconds without meaningful progress.

CPUs also switch instantly and use the same physical pickups, swaps and reload durations as the player. A loaded sidearm takes priority over reloading an empty primary. **Settings → Director logs → CPU decisions** shows the first loaded gun and the time to equip it for each life. **None recorded** means the log has yet to observe a loaded gun ready in hand for that life.

**Friendly fire and betrayal in Squads.** Humans and CPUs follow the same rule. A friendly down gives a warning. A revive clears that down. Bleeding out, dying in a squad wipe or being finished by infected counts against the teammate who caused the down. A rival who executes a downed player takes responsibility for that death. The first friendly death triggers a private final warning. The second makes the offender Rogue for the rest of the match. Command broadcasts the change. No betrayal earns PvP points.

A Rogue survivor wears gray, loses squad markers and revive access, and has no redeployments. They can loot and extract alone. Every Rogue is independent, even from other Rogues. Fighting them never changes a squad’s reputation. Gunfire still reveals a temporary position. The combat feed, public reputation updates and extraction radio remain available.

Hold **Tab** to check each squad’s reputation. Squads start each round **Unknown**. Starting a fight by damaging another squad adds one point. Further hits and retaliation in that exchange add nothing until both sides have gone a minute without damaging each other. Finishing a downed rival adds two points even during retaliation. These points are separate from your personal score.

At one point a squad becomes **Suspicious**, at two **Hostile**, and at four **Ruthless** if it has targeted multiple squads or finished a rival. CPUs weigh that reputation when deciding whether to engage or move away. Command can warn you once per hostile rival squad, with at least 30 seconds between warnings and none in the final minute.

The feed below your squad shows the five newest survivor downs and deaths, special infected kills, squad eliminations, reputation changes and revives on your team. Each line lasts eight seconds and fades over the last two. Weapon icons identify reported player attacks. Walker and Crawler kills stay out of the feed. Director logs include reputation changes and CPU responses.

Rival squads can pass each other. Aggressive and opportunistic squads can initiate fights over shared supplies during Gather and at close encounters during Make the run. Damaging another squad gives it a minute to retaliate. Once the exit is confirmed, even cautious squads may fight nearby when seats are scarce. You can choose when to engage throughout.

For four seconds after a direct hit, a CPU prioritizes the visible attacker within its 49-unit scan range. A nearby idle Walker no longer blocks a shot at a hostile survivor. Infected inside eight units and visible attacks aimed at the CPU can take priority. Under fire, CPUs can interrupt a rescue and sidestep toward cover while facing the shooter. A CPU with only a knife can back away from a distant attacker. Boarding keeps its close-range engagement rule.

In **CPU decisions**, each **Aimed at** line counts firearm attempts toward one survivor, including attempts to finish a downed opponent. It lists how often the target had recently hit that CPU and the mean range in map units. These are decisions before accuracy, obstruction and interception. Check the survivor history for damage taken.

Every new **Director logs** export includes the engine revision at compile time, a short WebAssembly fingerprint and the web revision at page load. A cached engine can have an earlier revision than the web scripts. `+local` means the corresponding source had uncommitted changes. Older rounds show **Build · not recorded**. Crash downloads also include the available build IDs.

For a friendly-fire review, check the shooter's history for downs and revives that cleared them. **Round review → Squads and extraction** records the cause of death after a friendly down. Warnings and Rogue declarations appear separately when the server sends them.

In **Settings → Director logs**, choose **CPU decisions** to see roles, leader separation and rescue assignments. The round review records each squad’s first arrival within 90 units of a supply destination, recent stances and regional pacing counts. A hostile stance records willingness to engage. Check opponent damage to confirm a hit.

## Blackwood survival round

In Blackwood Squads and Rogues, all survivors start with a knife, 100 health and no armour. Search **inside buildings** for weapons. Each starting district has four guaranteed pistols, shared with everyone else. Try the next room if another survivor gets there first. Press **E** to take a weapon. Walk over medicine and armour to collect them.

When infected lose a target, they investigate its last known position and then wander in short, random stretches with pauses. They can still respond to sightings, gunfire, sirens and horde orders. When a lamp post, crate or other obstacle blocks pursuit, Walkers and Predators look for a short path around it using their own body size. They still follow the map routes around larger obstacles.

- Press **E** near a firearm to stow it. The HUD shows its loaded and spare rounds. You keep your current weapon in hand. A fresh pistol starts with **20 loaded / 40 spare**. An assault rifle starts with **30 loaded / 60 spare**.
- A fresh **AD-81 sniper rifle** comes with **5 loaded / 10 spare**. It uses a normal firearm slot. Hold **right click** to zoom, let the scope settle and left-click to fire. Release right click to return to third person. Shots are 1.5 seconds apart.
- A fresh **V-19 CS shotgun** comes with **7 loaded / 14 spare**. Click once per shell. Shots are 0.88 seconds apart. The spread can catch several targets, including teammates. Get close to deal the most damage.
- A direction and distance hint appears for the nearest unobstructed grenade, shotgun or sniper pickup within 22 map units. Move within 4.5 units for the **E** prompt. Solid cover still blocks pickups.
- Walk over a gun matching **either firearm slot** to collect reserve ammo automatically, even with your knife or a grenade out. Pistols give up to **40** rounds (120 spare max), assault rifles **60** (180 max), shotguns **14** (42 max), and snipers **10** (30 max). Loaded rounds are separate. The pickup fills only the remaining space. If your reserve is full, the gun stays available to others.
- A matching gun supplies ammo instead of occupying a second slot. Map guns respawn on their normal timer. Leave the pickup radius and return to collect again. A dropped gun gives at most the rounds it still contains, up to the usual pickup amount, and does not respawn.
- **1** and **2** select firearm slots. **3** always selects the knife. Scroll to cycle occupied slots. Switching between carried weapons is instant. A primed grenade must be released first.
- Press **E** to take a grenade. Rail Yard has the highest grenade chance per random pickup. Carry up to two separately from both guns and the knife. **4** or the **mouse wheel** equips a grenade. Hold **left click** to start the three-second fuse. Release to throw and automatically draw your previous weapon. The countdown starts in your hand, so a quick click gives you the most time to get clear.
- Explosions can hurt you, teammates, rivals and infected within ten map units. Solid cover blocks damage. The blast alerts the Director and draws nearby idle infected to the explosion. CPUs do not collect or throw grenades.
- With both slots full, select a firearm and hold **E** for 0.75 seconds to exchange it with the nearby gun. Releasing early or leaving the pickup cancels the swap. **G** drops the equipped firearm and returns you to the knife. Dropped weapons keep their magazine and spare ammo. The oldest drop is removed if there are more than 96 loose guns.
- Firing the last round starts a reload immediately if you have spare ammo. Press **R** to reload early. A pistol takes 1.8 seconds, an AD-81 takes 1.95 seconds, a V-19 takes 2.4 seconds and an assault rifle takes 2.5 seconds. You cannot fire while reloading. Switching before the reload finishes cancels it without transferring rounds. Empty firearms stay in their slot.
- Health packs immediately restore up to 33 health. Helmets add 25 armour and vests add 50. Both bars cap at 100. There is no stored medical inventory.
- Ambient Walkers start at **5.2 map units per second**. Active Squads waves run at **9.36**, including roaming packs on the march. Regular wave assignments last up to 30 seconds. Rogues retains **8.32**. Wave Walkers follow sightings and loud shots, remember the last sighting for 14 seconds and can lose the trail. A siren can divert Walkers that have lost sight of a target. Outside waves, wounded Walkers run at **8.32** with 19–53 HP. At 1–18 HP they sprint at **10.4** even in a wave. A knife hit leaves a healthy Walker at 4 HP.
- A Walker that hears **two different Walkers** take damage within four seconds runs at **8.32** for six seconds. Each hit must be within 48 units of the listener. Lethal hits count. More hits on different Walkers can extend the run. Walkers with no visible target investigate the disturbance. Those already attacking keep their target and swing timing. Wound speed persists after the alarm ends.
- Living Walkers block a head-on run. They steer around each other in open ground and wait for space at bottlenecks. The front ranks can block a rear Walker's view of a distant survivor. It can investigate a last sighting or gunfire and reacquire a target through a gap. At close range it can still sense you. A falling Walker stops blocking immediately.
- A Walker starts a swipe within **2.85 units**. After **0.4 seconds**, it needs a clear line to you within **3.2 units** to deal **14 damage before armour**. Hit or miss, it waits **1.05 seconds** before starting another swipe. A swipe does not restrain you. Eight hits down an unarmoured survivor at 100 HP and four more can finish them.
- Keep moving during an infected windup. Walkers swipe, Stalkers close quickly, Screamers attack a ranged spot, Brutes charge and slam and the Apex can strike multiple survivors nearby. The separate showcase encounters below use their own tuning.

### Lives, revives and wipes in Squads

- Lethal damage leaves you downed with 50 HP. Opponents and infected can finish you. The bleed-out timer starts at 60, 30 or 15 seconds depending on the phase.
- Hold **F** beside a downed teammate for three seconds to revive them with 40 HP. Revives work in all three phases and preserve your gear. You cannot revive opponents.
- Before **04:00** you can return any number of times while a teammate remains standing. After a finish or bleed-out, wait **20 seconds** during Gather or **30 seconds** during Make the Run. You return to your starting district with 100 HP, no armour and only a knife.
- At **04:00**, anyone still waiting on a surviving squad returns immediately. Command confirms the exit over the radio. From here on, a finish or bleed-out is permanent. Survivors expelled from a squad never redeploy.
- When nobody on a squad is standing, all its downed and waiting players are permanently out. If every squad is wiped, the round ends immediately. The last standing player still has to extract to win.

## Blackwood loot by area

The server rolls **106 pickups** at the start of each round. All survivors see the same layout. A map item that respawns returns to the same spot as the same item. Guns dropped by survivors and the two timed supply caches are separate.

Each of the **46 guaranteed guns** has two possible positions with equal odds. The remaining **60 pickups** roll independently. The percentages below apply to each of those random pickups, so a building can have several of the same item. A particular shotgun or sniper rifle can be absent in a round.

| Area | Guaranteed guns | Random pickups | Pistol | Rifle | Shotgun | Sniper | Grenade | Health | Helmet | Vest |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Cedar Heights | 4 pistols | 3 | 10% | 0% | 3% | 0% | 17% | 45% | 20% | 5% |
| North Orchard | 4 pistols | 3 | 6% | 2% | 7% | 0% | 20% | 40% | 20% | 5% |
| Blackwood Dairy | 4 pistols | 3 | 4% | 0% | 12% | 0% | 19% | 40% | 20% | 5% |
| Motor Works | 4 pistols | 3 | 4% | 5% | 5% | 0% | 21% | 35% | 20% | 10% |
| School and clinic | 2 pistols, 2 rifles | 8 | 4% | 10% | 5% | 6% | 10% | 50% | 10% | 5% |
| Market Square | 4 pistols, 2 rifles | 6 | 5% | 12% | 10% | 5% | 18% | 30% | 12% | 8% |
| Pine Trail | 2 rifles | 8 | 2% | 10% | 12% | 15% | 16% | 25% | 12% | 8% |
| Freight Road | 2 pistols, 2 rifles | 6 | 2% | 18% | 10% | 8% | 20% | 20% | 12% | 10% |
| North houses | 2 pistols, 2 rifles | 4 | 5% | 8% | 5% | 2% | 15% | 45% | 15% | 5% |
| South houses | 2 pistols, 2 rifles | 4 | 7% | 5% | 8% | 0% | 15% | 45% | 15% | 5% |
| Highway Gate | 2 rifles | 4 | 0% | 20% | 5% | 5% | 25% | 25% | 10% | 10% |
| Helipad | 2 rifles | 4 | 0% | 15% | 5% | 5% | 15% | 35% | 10% | 15% |
| Rail Yard | 2 rifles | 4 | 0% | 20% | 10% | 5% | 30% | 15% | 10% | 10% |

Pine Trail offers the best chance of a sniper rifle per random pickup. School and clinic has the highest chance of medicine. The [loot table](../../tools/content/checkpoint_loot.py) lists every candidate position and its area's odds.

## Explore Blackwood

Choose **World map** in the menu or hold **Caps Lock** during play. The red dot shows your position, blue diamonds mark possible starting areas and green circles mark the three extraction sites. The map is north up. Choose **Exit details** for the [central site plan](../../apps/player/checkpoint.svg).

The 1,024 × 1,024 grid now includes an outer ridge and a 16-unit solid engine border. Each corner has four spawn slots, a paved approach to a crossroad and a secondary route. The north and south crossroads meet the central highway. Pine Trail and Freight Road bypass the center to the west and east. The world map marks the new buildings in cream and the barns, workshops and depots in orange. Short dark lines mark entrances and bridge connections.

| Area on seed 173 | Landmarks and routes |
| --- | --- |
| Cedar Heights · NW | Apartments, clinic, parking garages, office, market, shop with upstairs flat and freight mezzanine in the Dense layout |
| North Orchard · NE | Harvest tracks, packing conveyors, a two-story farmhouse and cold storage |
| Blackwood Dairy · SW | Twin silos, milking stalls, a hayloft with two stairs and farmhouses |
| Motor Works · SE | Hydraulic lifts, a three-level garage linked to dispatch and loading sheds |
| North campus | Classrooms, library and a gym cut-through west of the highway, wards and triage east of it |
| Market square | Arcades, apartments over shops, a diner and two service courts |
| Pine Trail | A ranger porch, saw sheds and a wooded bypass to the hangar at B |
| Freight Road | Depot, loading sheds and two container cross-aisles leading to C |
| North Ridge | Radio hut with a side door onto the school service road and a supply pickup behind the equipment bank |
| South Woods | Timber shelter with a covered path between the two flanks of the market and supplies near the trail map |
| Highway Gate | Raised toll arm, an inspection booth and a queue lane around the truck |
| Helipad | Windsock over the hangar, a passage past the litters and a separate ambulance approach |
| Rail Yard | Platform signals, two walk-through cars and a second track crossing west of the platform |

Look for orange stair edges and floor numbers to find the upper routes. Most other buildings have ground-floor interiors with two opposing doors. Look for a small supply cabin south of Market Square and another among the containers on outer Freight Road. The upper walls and canopies on these small cabins are scenery.

**Squads** starts the first squad in the selected district and randomly assigns the other three teams to the other districts. Both modes select one exit for the round. At 04:00 remaining, a small arrow points to the active exit and shows distance in map units (u). When the exit is off screen, follow the arrow to turn toward it. All three signs are permanent landmarks. Only the selected site allows extraction, and only in the final four minutes.

Select a **Walkthrough start** and choose **Walk through the map without CPUs**. Starting at A, B or C faces you north toward that fixed exit. Starting in a district faces you along its inbound road and lets the server choose the exit. The five **Around town** choices face north toward their front doors. Hold **W** to walk inside. Walkthroughs keep the original clock and immediate entry during the final phase. They have no Director or defense countdown. This setting does not affect Play vs CPU.

| Site | Where to stand |
| --- | --- |
| A · Highway gate | Inside the yellow square beyond the gate, between the towers |
| B · Emergency helipad | On the center of the H, south of the B sign |
| C · Railway yard | In the striped square between the tracks, south of the C sign |

Stay within four units of the center. The visual markings are guides. At B the painted landing circle is wider than the extraction area.

The launcher runs [checkpoint.py](../../tools/content/checkpoint.py) during the local build. It produces the native map, materials, anchor definitions, terrain overview and a connected waypoint graph. The browser uses reverse edges to compute routes to each target. CPUs share a route to the selected extraction zone once revealed. Desert keeps its original waypoints. The blueprint is an illustration and does not drive gameplay.

This local build runs mode 22 with an embedded server in the tab. CPUs can get stuck and their aim is approximate. Gunfire and music play through Web Audio. Other standard engine effects remain disabled. The new Predator previews have their own optional warning sounds. Each tab runs an independent match. The existing Blackwood multiplayer prototype remains separate. Keep the generated bundle local under the original asset terms.

## Preview the Walkers

See [Creating zombies and sprites](../../docs/CONTENT.md) to add an appearance or a browser sprite.

Select **Blackwood**. Under **Walkthrough start**, scroll to **Character preview**. Pick a view, choose a Walker if prompted, then click **Walk through the map without CPUs**. Click inside the game to capture the mouse.

- **Walkers · Full lineup** shows all six characters in the dairy yard. From left to right they are the Farmhand, Nurse, Mechanic, Civilian, Soldier and Railway worker.
- **Walker · Follow me** starts with one Walker crossing the yard. Give them a few seconds to notice you. They turn, approach and stop about seven units away for inspection. Hold **S** for about a second to see them quicken their pace. Sidestep with **A** or **D** to watch them turn. After losing sight of you, they head toward your last known position for up to four seconds before returning to patrol.
- **Walker · Three angles** shows one character from the side, front and back. Walk around the figures with **WASD**.

In either single-character view, press **[** or **]** to cycle backward or forward through the six Walkers. Switching during pursuit preserves the current position and movement.

The launcher builds a 192-frame MD3 for each Walker from the [Farmhand rig](../../tools/content/farmhand.py), the [original skin](../../assets/zombies/farmhand.png) and [five additional skins](../../assets/zombies/). They share the idle, shamble, pivot, three pursuit speeds, swipe and collapse animations. Clothing and proportions vary. Movement speed, perception and collision dimensions are the same. The moving Walker checks world collision and can use waypoints to detour around cover. In regular matches a kill immediately stops attacks and leaves the falling body visible for four seconds. Walkers occupy no roster slots. These previews have no attacks, damage or blocking of player movement.

## Try the Stalker

Select **Blackwood → Walkthrough start → Stalker · Pounce encounter** and click **Walk through the map without CPUs**. Click the game to take control. **Stalker · Three angles** is a separate, passive view for inspecting the model.

- Watch the shoulders drop. The Stalker locks its direction when it crouches. Strafe with **A** or **D** to dodge. A miss leaves it staggered for two seconds.
- If pinned, tap **E** four times to shake it off. The preview also releases you after 4.5 seconds. You can still aim and shoot during a pin.
- Fire at the torso to interrupt an attack. Three hits defeat the Stalker. Press **Esc** and choose **Back to menu** to try again.

This encounter uses temporary tuning. The pin restricts movement without taking survivor health. The Stalker has one local target and a short memory of its last sighting. This walkthrough runs independently of the round Director.

## Try the other Predators

In **Blackwood → Walkthrough start**, choose a **Predator encounter** and click **Walk through the map without CPUs**. The first click inside the map starts the encounter. Turn off **Predator encounter sounds** in Settings for a silent preview. The HUD still shows each attack warning.

- **Screamer · Scream and spit** — Two nearby Walkers converge on the last marked position when the Screamer calls. On its next attack it spits at the spot you occupied during the windup. Step out of the green pool to restore normal movement speed. Shoot the swollen throat during the windup to interrupt either attack.
- **Brute · Charge** — Strafe when the Brute lowers its shoulders. The charge follows a straight line and knocks you back on contact. Lead it into a solid obstacle to stun it and deal double damage during recovery.
- **Apex · Highway gate** — One Apex starts at the highway extraction point. Back out of the red ring when it raises its arms. The slam knocks you away if you stay within reach.

Under **Character preview**, select **Predators · Full lineup** to compare the Stalker, Screamer, Brute and Apex from left to right. Each also has a passive **Three angles** view.

All encounters are repeatable by returning to the menu with **Esc** and **Back to menu**. The three new enemies have temporary health values of 5, 8 and 16. They affect movement without taking survivor health. The two escort Walkers only demonstrate the call. The Apex is guaranteed in its preview so you can practice. These walkthrough settings do not apply to the live solo round.

## Inspect the live Director

Start a normal **Blackwood** solo round with `./play-browser.sh`. In the browser console, inspect `window.OUTBREAK_DIRECTOR`. The embedded server publishes a new snapshot on its round update, roughly once a second and on life or phase changes. Walkthroughs and Desert do not enable this observer.

- `state` includes time in milliseconds, phase, revealed exit or null, team and life records, and a 3 × 3 regional summary. Positions are server foot coordinates. Missing or stale positions are null. Shots and downs cover the previous 15 seconds. Reloads do not count.
- `world` describes the population used for this evaluation. Its actor list is captured before each decision. The embedded server checks distance, visibility, collision, route and population before committing a spawn.
- `decisions` records recommendations and reasons by region. Check `accepted` for orders the engine actually executed. The 1,536 combined Walker and Crawler slots and three Predator slots apply across all regions, including pending allocations. The Apex uses one Predator slot and can appear at most once per round. These are provisional policy limits, not measured browser capacity.

Run the generated scenarios from the repository root with Node.js. No package installation is needed.

```sh
node tests/solo/horde-scenarios.cjs
node tests/solo/roaming-scenarios.cjs
node tests/solo/director-scenarios.cjs
node tests/solo/director-scenarios.cjs --json > /tmp/blackwood-director.json
```

The default Director test covers every slot occupancy from zero to 1,536 with empty, partial and full reservations. Add `--exhaustive` to check every split between active and pending slots.

The JSON includes the generated snapshots, simulated population and placement checks, and every proposed command. The simulator supplies regional occupants separately from idle Walkers available to move. Each spawn site represents a distinct prevalidated slot. These generated cases run independently of live matches.
