# Screamer skin and animation

- Worker — screamer, MAIN-screamer, owner-requested browser preview under the standing ticket override
- Phase — Local art prototype only. No change to P4 or T011 revision 0.1.
- Base — 89562caa. Preserved the existing .gitignore change and three untracked question notes.
- Files — web/solo/screamer.png, web/solo/screamer.py and this handoff
- Patch — Shared working tree for the lead to integrate

## Implementation status

The Screamer combines a vocal sac with an acid attack. The original 1,254 × 1,254 RGBA skin was generated with the built-in imagegen tool, using web/solo/farmhand.png to preserve UV layout. The art brief called for a stretched open jaw, cloudy eyes, a luminous yellow-green throat, spinal nodules, a torn aubergine jacket and stained field trousers. The throat color is painted into the texture. It does not emit dynamic light.

The mesh reuses the Walker topology, foot placement solver and rotation helper. The torso inflates during intake. The scream spreads the arms and shakes the jaw. The spit swings the upper body forward and compresses the sac. Seven 24-frame clips cover idle, a four-unit lope at 24 fps, windup at 24 fps, scream at 20 fps, spit at 30 fps, recoil at 30 fps and death at 24 fps. No runtime dependencies or shared API changes in this worker's files.

## Acceptance evidence

- PASS on Linux x86_64. The integrated generator produced 168 frames, 1,636 vertices, 2,824 triangles and 2,255,384 bytes. The final windup frame equals both release start frames. Both finish at the original stance. Ground contact was present in all frames. The idle height ranges from 6.23 to 6.30 world units.
- PASS for atlas coverage. Chromium canvas inspection found all UV vertices and 45 barycentric samples per triangle inside opaque horizontal runs with alpha above 238 and two pixels of horizontal padding.
- NOT RUN by this worker — Browser rendering, attacks and encounter gameplay. The lead owns those integrations. No simulation or test doubles used.

## Reproduction

Run from the repository root with the lead's generator integration.

```sh
file web/solo/screamer.png
python3 -B - <<'PY'
from web.solo.farmhand import mesh
from struct import unpack_from
m = mesh('screamer')
start, end = unpack_from('<ii', m, 100)
n, f, tri, _, uv, verts = unpack_from('<6i', m, start+80)
def frame(i):
    return m[start+verts+i*n*8:start+verts+(i+1)*n*8]
assert unpack_from('<i', m, 76)[0] == 168
assert frame(71) == frame(72) == frame(96)
assert frame(95) == frame(119) == frame(48)
assert end == len(m) == start+verts+168*n*8
assert all(min(unpack_from('<h', frame(i), 8*j+4)[0] for j in range(n)) == 0 for i in range(168))
print(len(m), n, f)
PY
```
