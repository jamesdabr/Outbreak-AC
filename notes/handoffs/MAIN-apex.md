# Apex skin and animated rig

- Worker — apex, assigned MAIN-apex in the owner chat under the browser character preview override
- Phase — Local character prototype only. T011 and P4 remain draft 0.1.
- Base — 89562caa with the existing .gitignore edit and three local question files untouched
- Patch — Shared checkout for lead integration, no worker commit
- Files — web/solo/apex.png, web/solo/apex.py and this handoff

## Implementation

The original 1254-square RGBA atlas pairs the front and back of one mutant. The rig adds a heavier right gauntlet, widened skull with a central crest and two swept-back temple horns, and a wider stance to the upright Farmhand topology. It plants alternating boots on approach, raises both arms during the roar, folds at the hips for a slam, recovers and falls onto the armored side. At rest the model is roughly 8.84 units high and 4.01 units wide. The highest raised hand reaches 10.17 units.

The local exporter uses the existing uv, pose and CLIPS hooks. The six 24-frame clips are idle at 8 fps, approach at 20 fps with six units per cycle, roar at 16 fps, slam at 30 fps, recovery at 12 fps and death at 16 fps. The armored fist reaches the floor 600 ms into the slam. No added dependencies.

## Evidence

- PASS — Linux x86_64, Python 3. The integrated farmhand.mesh('apex') emitted 1,939,928 bytes, SHA-256 8a96b45d041b743b59ced25a135b8ccdf52af8df7d5ce7cdd523df9649b7e399. All frames have floor contact. Run from the repository root.

```sh
python3 -B - <<'PY'
from web.solo import farmhand as f, apex as a
from struct import unpack_from
from hashlib import sha256
from pathlib import Path
original = a.pose
def check(v, p, s, clip):
    points = list(original(v, p, s, clip))
    assert len(points)==len(v) and min(z for _,_,z in points)==0
    if clip=='slam':
        hand=min(pt[2] for vertex,pt in zip(v,points) if vertex[3]=='arm')
        assert (hand==0) == (round(p*24)>=18)
    return points
a.pose=check
data=f.mesh('apex')
assert unpack_from('<i',data,76)[0]==144 and unpack_from('<i',data,104)[0]==len(data)
print(len(data), sha256(data).hexdigest(), sha256(Path('web/solo/apex.png').read_bytes()).hexdigest())
PY
```

- PASS — Following review of the first browser lineup, the revised idle mesh spans 1.70 units across the crown. The two outer horn tips reach 8.84 units and the central crest reaches 8.80 units. The atlas and UV coordinates are unchanged.
- PASS — Headless Chromium canvas readback of the PNG alpha plane at 55 barycentric lattice points per MD3 UV triangle. All 155,320 samples had alpha of at least 223. To repeat, decode the atlas at native size, take each triangle's UVs A, B and C and sample the floor of 1254 × (iA + jB + (9 − i − j)C) / 9 for nonnegative integers i and j with i + j ≤ 9.
- NOT RUN by this worker — Browser scene, AI, combat and extraction. Those behaviors remain outside the assigned asset files. No simulated actors or test doubles were added.

## Asset provenance

Built-in imagegen used web/solo/farmhand.png as the reference with transparent background. Final prompt follows.

> Use the reference as an exact square UV template for an original horror game texture atlas. Repaint both silhouettes of the same adult mutant, APEX, front on left, back on right, centered at x 25% and 75%. EXACTLY match the reference's arm angles, leg spacing, face and elbow positions and full height with boots, precise same pose and proportions. Ferocious massive imposing endgame infected with charcoal grey scaly hide, burning ember-red cracks in the skin, a crown of ivory bony growths ridged out of his skull, blazing ember eyes, open bellowing jaw of jagged teeth, prominent vertical ivory spine protrusions. Strong asymmetric pale bone plating on his anatomical RIGHT arm (leftmost arm in front, rightmost arm in back), shoulder and fist. His other arm sinewy dark charcoal with red cracks. Ragged remnants of a shredded dark oxblood prison jumpsuit tied around the waist, soot black torn cargo trousers, heavy armored work boots. Strong organic design, ominous, crisp detailed hand-painted game texture, high material contrast. Never clip the hands or feet. Exactly two orthographic views including heads, no objects or text. Everything outside figures transparent.
