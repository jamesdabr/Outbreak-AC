# Blackwood town and bypasses

- Worker — Codex in the owner chat
- Scope — The owner requested Blackwood map phases 3–8 under the standing instruction to proceed without ticket gating. The saved layout names areas without numbering these stages. The six sections below describe how this change groups the work. MVP governance, tickets and multiplayer contracts are unchanged.
- Base — 3627df89. The three existing untracked question notes are untouched.
- Files — source/src/{browser_map_profile.h,main.cpp,outbreaklayout.h,rendergl.cpp}, web/solo/{README.md,checkpoint.py,index.html} and this handoff.
- Patch reference — Commit containing this handoff.

## Implementation status

| Map phase | Work delivered in browser solo |
| --- | --- |
| 3 · Starting districts | Cedar Heights homes and alleys, orchard rows and packing shed, dairy barns and silos, Motor Works garages and dispatch lot |
| 4 · North campus | School, gym, clinic, supply shed, triage lane and abandoned bus |
| 5 · South market | Grocery, shops, loading yard, covered stalls and residential streets near the central exits |
| 6 · Bypasses and perimeter | Pine Trail station, logging camp, Freight Road depot and workshop, container lanes, woodland and ridge planting |
| 7 · Supplies and cover | Matching district pickup inventories, civic and roadside supplies, stalls, furniture, stalled vehicles, barriers and signs |
| 8 · Integration | Updated world map, five additional walkthrough choices, navigation clearance checks, native solid walls and a lighter Blackwood radar pass |

All 36 new buildings have one playable floor and opposing entrances. The layout uses the engine's single open height interval per grid cell. It uses existing model assets and local procedural textures. Trees are visual screening, with hard cover provided by walls, terrain and raised obstacles. The map uses a 156-unit fog distance. The radar skips the small prop models when baking its texture. The player view still renders them.

## Acceptance evidence

Linux x86_64, Emscripten 7.0.0, headless Chromium with software WebGL. Run `./play-browser.sh --no-open` and open the printed loopback address.

- PASS — Choose each of the 12 walkthrough starts, click the canvas, walk forward and hold M. The three exits, four squad starts and five town choices spawned at the expected positions. Movement updated the marker and releasing M closed the overlay. No runtime errors appeared. After final scenery changes, repeated all five town choices and walked at least 58 units north through their doors. Visually checked the market awnings, ranger and depot signs, and the generated world map. The final compressed map bytes were present in the local game.data and the overview matched the generator output.
- PASS — Blackwood and Desert Play solo both started in Gather with one human and 15 active CPUs across four squads. Hold Tab to inspect the roster.
- PASS — Generated map revision 4. The following command checks 16 unique team slots, 12 tour choices, 74 pickups, the same seven-item inventory in each starting district, model placement outside solid walls, four clear diagonal approaches, and reachability of the three exits from all 16,659 waypoints. The generator also checks the aisles and placement of the pickups, team slots, exits and tour anchors.

```sh
python3 -B - <<'PY'
from collections import Counter
from web.solo.checkpoint import Site, EXITS, SQUADS, WALKS, STARTS, ENTITY
s = Site()
s.build()
points, edges = s.routes()
assert len(s.buildings) == 36 and len(WALKS) == 12
assert len({p for group in STARTS for p in group}) == 16
assert all(i in edges[j] for i, neighbors in enumerate(edges) for j in neighbors)
for x, y, _ in EXITS:
    todo = [points.index((x, y, 2))]
    seen = set(todo)
    for i in todo:
        for j in edges[i]:
            if j not in seen:
                seen.add(j)
                todo.append(j)
    assert len(seen) == len(points)
    print(x, y, len(seen))
entities = list(map(ENTITY.unpack, s.entities))
items = [(e[0], e[1], e[4]) for e in entities if 3 <= e[4] <= 9]
assert len(items) == 74
assert all(s.cells[e[1]][e[0]][0] for e in entities if e[4] == 10)
for x, y, _ in SQUADS:
    local = Counter(k for i, j, k in items if abs(x-i) <= 132 and abs(y-j) <= 132)
    assert local == {3: 2, 4: 2, 6: 2, 7: 1}, (x, y, local)
    for step in range(177):
        cx = x + round(step*112/176)*(1 if x == 144 else -1)
        cy = y + step*(1 if y == 144 else -1)
        assert all(s.cells[j][i][0] and s.cells[j][i][1] == 0 and (i,j) not in s.blocked
                   for j in range(cy-4,cy+4) for i in range(cx-4,cx+4))
print(len(s.buildings),len(s.trees),len(items),len(s.entities))
PY
```

## Integration and limitations

This uses the browser solo launcher and embedded server. No new dependencies, network protocols or changes to round duration and extraction rules. The generator and solo map profile use revision 4. Only the first three walkthrough choices fix the active exit. Other starts leave it random. Local walkthroughs use the playable engine with CPUs disabled. Solo uses the existing CPU players. No simulated game outcomes were used.

Mac performance, human squad balance, every possible CPU encounter and a complete 15-minute match were not measured. Graph reachability does not guarantee that a moving CPU avoids every collision in combat.
