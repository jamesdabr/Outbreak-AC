# Blackwood terrain and district starts

- Worker — Codex in the owner chat
- Scope — Owner requested the next map construction step under the standing instruction to proceed without ticket gating. No governance or phase status changed.
- Base — 2cde7325. Three existing untracked question notes preserved.
- Files — source/src/{browser_map_profile.h,main.cpp,outbreaklayout.h,outbreaksolo.h,rendergl.cpp,server.cpp}, web/solo/{README.md,build.py,checkpoint.py,checkpoint.svg,index.html,serve.py} and this handoff.
- Patch reference — Source commit containing this handoff.

## Acceptance evidence

- PASS — Linux x86_64, Emscripten 7.0.0, headless Chromium. Run `./play-browser.sh --no-open` and open its loopback URL. Select Blackwood, choose each district under Walkthrough start, click the walkthrough button and capture the mouse. W moved inward from all four starts. Holding M showed the player's changing location. Releasing M closed the map. A later Cedar Heights pass verified the horizon fix and district sign.
- PASS — Play solo on Blackwood and Desert. Both opened with 15 CPUs and no reported runtime errors.
- PASS — Run the following from the repository root to rebuild the grid in memory and verify that every waypoint has a path to each extraction center. The generator also checks clearance and proximity to the graph for all 16 spawn slots. The final graph has 17,996 nodes.

```sh
python3 -B - <<'PY'
from web.solo.checkpoint import Site, EXITS
s = Site()
s.build()
points, edges = s.routes()
incoming = [[] for _ in points]
for i, neighbors in enumerate(edges):
    for j in neighbors:
        incoming[j].append(i)
for x, y, _ in EXITS:
    todo = [points.index((x, y, 2))]
    seen = set(todo)
    for i in todo:
        for j in incoming[i]:
            if j not in seen:
                seen.add(j)
                todo.append(j)
    assert len(seen) == len(points)
    print(x, y, len(seen))
PY
```

- NOT RUN — macOS, full match, CPU traversal of every route, frame-rate profiling, multiplayer.

## Implementation status

Terrain, district surfaces, roadside signs, cover, bypasses, highway, crossroads, spawn anchors and a generated overview are implemented. The school and market plots are reserved. Neighborhood buildings, detailed forest and industrial scenery remain future work. From the closest graph node at each district center, shortest routes to the exits measure 534–936 units, about 33–59 seconds at 16 units per second. Actual traversal can differ due to diagonal movement, acceleration, collision and combat.

## Integration and questions

Revision 3 of the browser map keeps all three extraction anchors. Walkthrough uses the first three choices for fixed exits and the four district choices for random exits. Solo route data now stores reverse adjacency and computes next hops on demand. Regenerate both local map graphs with the launcher. No new dependencies or network changes.
