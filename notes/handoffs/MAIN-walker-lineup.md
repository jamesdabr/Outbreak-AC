# Blackwood Walker lineup

- Worker — Codex with civic_walkers and industrial_walkers at the owner's request
- Scope — Browser character previews under the owner's ticket override. No phase or contract revisions changed.
- Base — 15e7d01b. Three existing untracked browser question notes remain untouched.
- Patch — The commit containing this handoff
- Files — Browser preview selection and rendering in source/src/{browser_map_profile.h,main.cpp,outbreaksolo.h,rendergl.cpp,rendermodel.cpp}. Launcher, model generation and instructions in web/solo/{README.md,build.py,checkpoint.py,farmhand.py,index.html}. New skins and UV mappings in web/solo/walkers/. See the [civic](MAIN-walker-civic.md) and [industrial](MAIN-walker-industrial.md) handoffs for asset details.

## Implementation status

The Nurse, Mechanic, Civilian, Soldier and Railway worker join the Farmhand. Each has distinct clothing and body proportions. They share animation, movement and collision rules. The lineup and three-angle views display idle poses. Follow me uses the existing preview pursuit logic. No new dependencies, simulated players, regular match spawns, attacks or damage.

## Acceptance evidence and reproduction

- PASS on Linux x86_64 with Emscripten and headless Chromium. Run `./play-browser.sh`, choose Blackwood, then under Walkthrough start select Walkers · Full lineup. Launch the walkthrough without CPUs. Compare with the [in-engine capture](MAIN-walker-lineup.png).
- PASS in Follow me. Cycle with the bracket keys. Move backward with S, switch again and watch the approaching Walker.
- PASS in Three angles. Cycle through all six models to inspect the side, front and rear views.
- PASS for all six generated MD3 files and skins in game.data. The integrated end caps keep each triangle on one texture island. Final counts supersede the earlier skin checks. Each mesh has 1,636 vertices, 2,824 triangles and 96 distinct frames.
- PASS for regular solo startup on Blackwood and Desert. Press Tab after starting each match. Both showed 15 CPUs and no runtime errors in window.OUTBREAK_DIAGNOSTICS.
- NOT RUN on macOS.

To repeat the mesh audit from the project root, set GAME_DATA to the generated game.data path and run

```sh
python3 -B - "$GAME_DATA" <<'PY'
from web.solo.farmhand import mesh, skin_path, VARIANTS
from struct import unpack_from
from pathlib import Path
from hashlib import sha256
from re import findall
import sys
menu=Path('web/solo/index.html').read_text().split('<select id="walker">')[1].split('</select>')[0]
assert list(VARIANTS)==findall(r'<option value="([a-z]+)">',menu)
seen=set()
bundle = Path(sys.argv[1]).read_bytes() if len(sys.argv)>1 else None
for name in VARIANTS:
    data=mesh(name)
    count,=unpack_from('<i',data,76)
    start,end=unpack_from('<2i',data,100)
    assert end==len(data) and count==96
    n,m=unpack_from('<2i',data,start+80)
    tri,_,tex,verts=unpack_from('<4i',data,start+88)
    assert start+verts+count*n*8==end
    uvs=[unpack_from('<2f',data,start+tex+8*i) for i in range(n)]
    assert all(0<=v<=1 for pair in uvs for v in pair)
    for i in range(m):
        ids=unpack_from('<3i',data,start+tri+i*12)
        assert all(0<=j<n for j in ids)
        assert len({uvs[j][0]>.5 for j in ids})==1
    positions=[data[start+verts+8*n*i:start+verts+8*n*(i+1)] for i in range(count)]
    assert len(set(positions))==count
    for frame in positions:
        assert min(unpack_from('<h',frame,i*8+4)[0] for i in range(n))==0
    skin=skin_path(name).read_bytes()
    seen.add(sha256(skin).digest())
    if bundle is not None: assert data in bundle and skin in bundle
    print(name,count,n,m,len(data))
assert len(seen)==6
PY
```
