# Blackwood Brute skin and animation

- Worker — brute, assigned MAIN-brute by the coordinating chat under the owner's browser prototype override
- Phase — Local character preview only. P4 and T011 revision 0.1 stay in draft.
- Base — 89562caa. The existing .gitignore change and three untracked browser question notes remain untouched.
- Files — web/solo/brute.png, web/solo/brute.py and this handoff
- Patch — Shared tree for lead integration

## Implementation status

The Brute is a scarred foundry worker in torn red overalls and dark wrist wraps. The upright Walker topology gains enlarged shoulders, clenched hands and a forward shoulder drive. The foot cycle and knee bends follow the stride. The support point shifts from heel to back during the fall.

The six 24-frame clips are idle, run, crouch idle, attack, pain and death. Run covers four world units per second and the attack cycle covers sixteen. The brace reaches full compression at 1.15 seconds, stun ends at 2.3 seconds and death settles at one second. The resting crown reaches 7.07 units and the charge lowers it to 5.63 or less. These are presentation timings aligned with the encounter preview. Actor movement, targeting, hit responses and gameplay rules belong to the lead integration.

## Acceptance evidence

- PASS on Linux x86_64. The integrated Python mesh builder produced 144 frames, 1,636 vertices, 2,824 triangles and 1,939,928 bytes. Every clip has 24 distinct frames. All frames touch the ground and all UVs and indices are in range. Run the check below from the repository root.
- PASS for the 1,254-square RGBA texture. Node read the PNG using the existing Playwright PNG decoder and sampled all 45 barycentric grid points per triangle at eighth intervals. All 127,080 samples had alpha at least 245. No build dependency added.
- PASS for standalone Chromium WebGL mesh inspection at multiple angles and poses. The first inspection identified open fingers and thin bent calves. The corrected geometry showed closed fists and rounded knees.
- NOT RUN by this worker — Integrated browser encounter, normal matches or macOS. No gameplay simulation or performance claims.

```sh
python3 -B - <<'PY'
from struct import unpack_from as read
from web.solo.farmhand import mesh
b = mesh('brute')
start, end = read('<2i', b, 100)
n, m, faces, _, uv, verts = read('<6i', b, start+80)
frames = read('<i', b, 76)[0]
assert frames == 144 and end == len(b) == start+verts+n*8*frames
assert all(0 <= x <= 1 for x in read('<%df' % (2*n), b, start+uv))
assert all(0 <= x < n for x in read('<%di' % (3*m), b, start+faces))
poses = [b[start+verts+n*8*i:start+verts+n*8*(i+1)] for i in range(frames)]
assert all(len(set(poses[i:i+24])) == 24 for i in range(0, frames, 24))
assert all(min(read('<h', p, 8*k+4)[0] for k in range(n)) == 0 for p in poses)
print(frames, n, m, len(b))
PY
```

## Asset provenance

Built-in imagegen with the project Farmhand atlas as reference, transparency enabled. Final prompt follows.

Create a new original horror game BRUTE monster texture atlas aligned with the provided reference. Exactly match the square canvas, orthographic A-pose, front figure on left, rear of same character on right, arm and leg angles, elbows, wrists, knees, head height, boot positions and full-body framing. Preserve the alignment because this texture will wrap a 3D model. Repaint the figure as a grotesquely muscular adult infected foundry worker with disproportionately muscular upper arms, broad shoulders, colossal knuckles and clenched blocky fists. Distinctive bald heavy skull, craggy broken nose, glowering tiny pale eyes, clenched uneven teeth, thick low brow, ashen bruised purplish-grey leathery skin with heavy rocky calluses. Dense mutant scar tissue coats one shoulder like broken shale. Ripped sleeveless oxblood red industrial boiler suit tied off at the waist with faded black heavy duty belt and worn steel buckle. Torn dark charcoal undershirt stretched across chest, worn red industrial suspenders over the shoulders. Soot-black forearm wraps, exposed scarred fists, faded industrial off-white reflective bands around both shins, dirty steel-toed black boots. Keep each design detail consistent in front and back. Detailed grungy hand painted survival horror game texture with high contrast detail and even diffuse lighting, perfect bilateral leg and arm positions. Transparent background, no props, no text or labels, no floor, no crop.
