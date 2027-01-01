# Blackwood vertical movement test

## Playable town checks

Run `python3 -B tests/outbreak/blackwood-vertical/run.py --out /tmp/outbreak-town --town 173 --density dense --jobs 4` with the browser toolchain active. Repeat in fresh output folders with seeds 421, 934 and 92356 to exercise all four orientations and both bridge lengths. The town option uses the same map and route generator as Blackwood in the player and match builds. Each location gets a trace folder and an `encounters.log`. Reduce `--jobs` on machines with limited memory.

The survivor walks in through the front door, climbs each internal flight and returns to the street via the connected garage or the same stairwell. Separate encounters check deck occlusion, Walker and Apex stair pursuit, garage access, skybridge crossings and Walker attacks on survivors standing on beds. A separate chase tests both flights from the street to a third-floor apartment. Infected start with one investigation cue. They must damage the stationary survivor on the intended floor without stalling. These checks stage the actors and suppress Director orders. Play a regular CPU round to assess natural crowd pressure.

The town run also tests the hayloft loading stair and each through building, including cross-aisles. For each aisle the player walks through, then a Walker and an Apex approach from opposite ends in separate encounters. Two more approaches per extraction site test that the infected can still reach a survivor at the boarding point.

| Location | Survivor and infected routes | Rival firing angle |
| --- | --- | --- |
| Motor Works | Drive the survivor up both vehicle ramps, then walk down the independent stair. Chase from street to roof and across the dispatch bridge. | From the bridge a shooter can see the near landing. The stair core screens the turn onto the next ramp. |
| Market Square diner | Cross from the booths through the kitchen to the delivery court. Climb to the private flat and return. | The counter hatch permits fire into the kitchen. Its end post interrupts the shot from the front step to the delivery entrance. |
| Highway townhouses | Use the transverse flight to the study or pass through the kitchen to the back yard. | The upstairs opening looks down the street. The stair partitions screen the back door from the front. |
| North campus | Walk the hospital courtyard stair both ways. Chase a survivor upstairs from each ward entrance and the school delivery door. | The courtyard gives an attacker a second approach to a defended hospital lobby. |

The firing tests trace real shots and infected sight in both directions for the first three rows. They check those particular positions. A match with rival squads is still needed to evaluate the relative strength of the positions. The town run also repeats the Highway Gate tests on the layered map, including every remaining tall crate, the truck and the eight-Walker crowd.

## Adding a building to Blackwood

Start with the [Blackwood location review](../../../docs/blackwood-map-design.md#review-each-location-before-drawing-the-final-walls). Sketch the paths of a survivor, a rival and pursuing infected on the same plan before selecting a building style.

1. Add the building's materials to `STYLES` in [town_buildings.py](../../../tools/content/town_buildings.py). In `plan`, compose a list of floors. For example, `Floor('desk','records',('rear',))` puts workstations in the open front room and a file room behind a partition with a hall door. The lot's random stream controls compatible front and rear swaps.
2. Reuse furniture in [town_interiors.py](../../../tools/content/town_interiors.py) or add a room to `furnish`. Place blocking pieces with `solid` and use `box` or `face` for details. Keep the doorway approaches clear at local x 33, y 9 and 39. Test raised furniture from the middle and edges.
3. Assign a lot in [town_districts.py](../../../tools/content/town_districts.py) or use [town.py](../../../tools/content/town.py) for Cedar Heights. The common stair core fits widths and depths of at least 48 in multiples of six. Use `emit` for a standalone building or `pair` to connect a garage. The diner has its own narrower service layout. See [town_streets.py](../../../tools/content/town_streets.py) for townhouses, street junctions and shop rows, [town_halls.py](../../../tools/content/town_halls.py) for through buildings and [town_details.py](../../../tools/content/town_details.py) for yard cover.
4. Run the town checks above, then inspect the result in regular Blackwood. On seed 173, compare Open, Mixed and Dense to confirm the same apartments persist. If footprints change, update the standard menu coverage and player guide from `town.stats(site)`. Alternate layouts display the coverage stored in their generated bundles.

## Isolated test block

Can an occupied street run below a usable bridge, and can infected reach a survivor upstairs? This fixture builds one clinic and garage block in the embedded game engine. It fits two staircases, a street at height 0, a deck and bridge at 12, and a clinic roof at 24. These are game units.

## Highway Gate cover

The harness also runs cover encounters on the normal Blackwood map and saves their traces under `highway/`. A Walker starts on clear ground north of each crate stack and must damage a stationary survivor on top. Tests also cover the truck, climbing down, a concealed survivor behind a stack and eight Walkers competing for space.

On the south Highway Approach bank, a survivor waits on the crest or halfway up. Test the low slope, the dirt cut, the 11-unit back wall and a pack of eight starting together behind the bank. The pack must round the bank and climb without overlapping or snapping to the top. The west perimeter guard checks that a sound on top cannot grant an immediate pull up a sheer wall. On layered towns, 512 samples compare indexed routes, shot impacts and spawn visibility against full searches.

When adding standable cover, test a stationary survivor in the center and on the lip from several approaches. Walkers can pull up to eight units **per pull** onto solid terrain with six units of headroom. The body must clear the face and landing. Each pull takes 900 ms and a drop takes 450 ms. For higher floors, suspended decks or models without terrain support, give infected a route via stairs or ramps and verify they can land a hit. Otherwise keep the surface inaccessible to survivors.

## Bridge and building results

All 130 encounters completed without a movement stall. Each of the three bridge spans was tested in four rotations. An additional control kept the 48-unit geometry and starting positions identical and aligned the navigation grid to the center of the bridge. Times below are seconds from staging to the first hit on the stationary survivor in the clinic. All four rotations gave the same times.

| Span | Bridge paths | Walker | Apex | Eight Walkers | Nodes | Undirected edges |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 36 | 2 | 19.90 | 15.65 | 19.05 | 468 | 849 |
| 48 | 2 | 22.20 | 17.40 | 21.35 | 472 | 855 |
| 60 | 2 | 24.50 | 19.10 | 23.65 | 476 | 861 |
| 48 | 1 | 22.85 | 18.05 | 23.10 | 465 | 841 |

With occupied landings influencing route choice, the two-path crossings split six Walkers on one side and two on the other. In the control all eight passed within 2.2 units of the centerline. The two-path grid also changes the approach to the stairs and the final turn in the clinic. The 1.75-second difference measures the entire approach. These are deterministic checks on one block. They cannot establish a town-wide population or extraction timer.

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
