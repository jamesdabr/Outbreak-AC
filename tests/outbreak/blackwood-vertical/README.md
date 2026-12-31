# Blackwood vertical movement test

## Playable town checks

Run `python3 -B tests/outbreak/blackwood-vertical/run.py --out /tmp/outbreak-town --town 173 --density dense` with the browser toolchain active. Repeat with seeds 421, 934 and 92356 to exercise all four orientations and both bridge lengths. The town option uses the same map and route generator as Blackwood in the player and match builds. Each connected pair gets a separate trace folder.

The survivor walks up from the street, crosses the bridge, climbs to the third floor where present and returns to street level. Separate encounters check deck occlusion, Walker pursuit on each staircase and across the bridge, and an Apex starting outside the garage. Infected start with one investigation cue. They must damage the stationary survivor on the intended floor without stalling. These checks stage the actors and suppress Director orders. Play a regular CPU round to assess natural crowd pressure.

## Isolated test block

Can an occupied street run below a usable bridge, and can infected reach a survivor upstairs? This fixture builds one clinic and garage block in the embedded game engine. It fits two staircases, a street at height 0, a deck and bridge at 12, and a clinic roof at 24. These are game units.

## Highway Gate cover

The harness also runs 18 encounters on the normal Blackwood map and saves their traces under `highway/`. A Walker starts on clear ground north of each of the ten crate stacks and must damage a stationary survivor on top. At the stack near the east cabin, the first hit took 2.75 seconds from the tall side and 3.90 seconds via the lower crate. These times include approach, climbing and attack windup. An exposed survivor at the edge could be hit from below in 1.60 seconds.

The other cases cover the truck, climbing down, eight Walkers competing for space, a concealed survivor behind the stack and an 11-unit perimeter wall. The crowd must reach the survivor without overlapping or snapping off the ledge. The wall must stop a pursuing Walker even with a sound cue on top.

When adding standable cover, test a stationary survivor in the center and on the lip from several approaches. Walkers can pull up onto solid terrain with a top up to eight units above street level and six units of headroom. The body must clear the face and landing. Each pull takes 900 ms and a drop takes 450 ms. For higher floors, suspended decks or models without terrain support, give infected a route via stairs or ramps and verify they can land a hit. Otherwise keep the surface inaccessible to survivors.

## Bridge and building results

All 130 encounters completed without a movement stall. Each of the three bridge spans was tested in four rotations. An additional control kept the 48-unit geometry and starting positions identical and aligned the navigation grid to the center of the bridge. Times below are seconds from staging to the first hit on the stationary survivor in the clinic. All four rotations gave the same times.

| Span | Bridge paths | Walker | Apex | Eight Walkers | Nodes | Undirected edges |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 36 | 2 | 19.90 | 15.65 | 19.05 | 468 | 849 |
| 48 | 2 | 22.20 | 17.40 | 21.35 | 472 | 855 |
| 60 | 2 | 24.50 | 19.10 | 23.65 | 476 | 861 |
| 48 | 1 | 22.85 | 18.05 | 23.10 | 465 | 841 |

In each two-path layout four Walkers passed on each side, about three units from the centerline. In the control all eight passed within 2.2 units of the centerline. The two-path grid also changes the approach to the stairs and the final turn in the clinic. The 1.75-second difference measures the entire approach. These are deterministic checks on one block. They cannot establish a town-wide population or extraction timer.

## Reproduce

Activate the browser build toolchain and run from the repository root with Python, Emscripten and Node available.

```sh
out=$(mktemp -d)
python3 -B tests/outbreak/blackwood-vertical/run.py --out "$out" --matrix
```

Omit `--matrix` for the default 48-unit, two-path block. Use `--object-cache PATH` to reuse local authority objects. The default layout is saved directly under the output directory. The others go into `centerline` and `span-*-turn-*` subdirectories. Each contains a native map, routes, a block description and one JSON trace per encounter. Frames use block-local coordinates, actor foot height and milliseconds since staging. Event times come from the match clock, which starts one 50 ms tick before staging.

## What the checks exercise

- [block.py](block.py) adds native collision volumes for the slabs, landings and one-unit stair treads. It collects every usable level in a grid column, checks clearance and support along each edge, and rejects a disconnected graph. A half-cell offset fits two paths on a 12-unit deck.
- [fixture.cpp](fixture.cpp) loads the actual server code with test-only staging hooks. It checks that both route lookups recover every node, including stacked nodes. It sweeps every edge both ways with Walker and Apex bodies at quarter-unit intervals. The full matrix covers 44,404 directed body traversals. It also checks sight and shot rays in both directions through the bridge and roof, with an unobstructed control.
- [check.cjs](check.cjs) creates a fresh engine per encounter. A survivor walks above a Walker passing below without detection or damage. A separate survivor travels from the street to the roof and back via movement inputs, checking each landing. A Walker acquires a visible survivor upstairs without a cue. The other pursuit cases start with a single investigation point and exercise the garage, bridge, roof, both descents, an Apex and a pack of eight Walkers. Each chase must end in damage. The pack must get all eight across the midpoint by the first hit and use both lanes when available.

The production movement code detects layered Blackwood route files by their elevated nodes. It retains multiple nodes per grid cell, checks deck occlusion, remembers the target floor and breaks ties between equally short paths in opposite orders for alternating Walkers. The Director can still place new infected only at street level. The low-cover climb works on Blackwood's street graph without adding elevated nodes.

## Limits

The isolated test block uses a separate prototype of the clinic and garage. The game does not draw these collision volumes as architecture. The test graph covers only this block, with a raised ceiling to accommodate the Apex. It has no finished building meshes, walls, windows, railings or surrounding town network. The fixture stages the Apex directly and suppresses Director orders. It does not test natural spawn rates, human play, survivor bot tactics, camera clipping or full-town performance. The regular Blackwood map uses the playable town generator described above.
