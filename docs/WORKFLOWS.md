# Outbreak workflows

## Play a Blackwood round

1. [Start the launcher](../README.md). Select **Blackwood · Three exits → VS CPU**, choose a mode and click **Play vs CPU**. Click the canvas to capture the mouse.
2. **Gather, 12:00–08:00 remaining.** Find a weapon with **E** and equip it with **1** or **2**. Squads starts with four teams of four. Rogues starts with 32 independent survivors including you. Press **T** at a willing survivor's prompt to form a pair. Damaging your partner ends the pact.
3. **Make the run, 08:00–04:00.** Hold **Caps Lock** to compare [task routes](../web/solo/README.md#optional-tasks-during-make-the-run). Choose between immediate recon and shared supplies across town. A nearby siren can draw idle Walkers away from supplies. At 06:00 everyone learns which site was lost. Salvage there opens 15 seconds later.
4. **Extraction, last four minutes.** Eligible queued returns resolve at the phase change. Death is now permanent. Follow the confirmed exit marker. A standing survivor within 32 units advances the shared 60-second defense. Extra defenders do not speed it up. An empty area pauses progress and progress decays after ten empty seconds.
5. When **Board now** appears, enter the marked exit. Each survivor needs a seat, including each pact member. The round ends when seats fill, time expires or nobody remains standing. In the launcher, open **Settings → Director logs** to review the result.

Before extraction, Squads relies on a standing teammate for returns. Rogues can return alone. Hold **F** for three seconds to revive a downed teammate or partner. See the [Solo guide](../web/solo/README.md) for eligibility, exceptions and controls.

## Play with a second survivor

Start the combined game container with `docker compose up --build`. In two browsers open [the player](http://127.0.0.1:10000/) and select a mode and choose **Play online**. Use a private link or Quick Play. See [online Blackwood](player-menu-and-online.md) for the rules, checks and server limits.

## Test a roster on one computer

Use the same launcher address in two tabs. Choose **Online → Create private room** in one and open the invite in the other. Join, then lock as host. For Quick Play, select the same mode in both tabs. The second member starts a 30-second countdown. Dropping below two cancels it before lock. A lone player after 30 seconds can leave for a CPU game.

A locked roster is the end of this test. See [room behavior and browser checks](player-menu-and-online.md) and the [HTTP contract](API.md).

## Preview the player package

From the repository root, choose a destination that does not exist yet.

```sh
./deploy/build-client.sh deploy/out/preview
python3 -m http.server 8080 --bind 127.0.0.1 --directory deploy/out/preview
```

Open [the preview](http://127.0.0.1:8080/). Check that both CPU modes launch, settings work and Online is absent. Stop with **Ctrl+C**. For another build use a fresh path in both commands. Review asset permissions before distribution.
