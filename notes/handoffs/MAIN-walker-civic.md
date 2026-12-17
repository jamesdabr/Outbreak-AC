# Nurse and Civilian Walker skins

- Worker — civic_walkers, assigned MAIN-walker-civic in the owner chat
- Base — 15e7d01b with three untracked question notes preserved
- Scope — The owner requested two subagents for the remaining Walker variations under the existing browser preview override. No change to MVP phases, tickets, or governance.
- Files — web/solo/walkers/nurse.png, web/solo/walkers/civilian.png, web/solo/walkers/civic.py, notes/handoffs/MAIN-walker-civic.md
- Patch — Shared tree for lead integration

## Implementation

Two original RGBA texture atlases reuse the Farmhand rig. The Nurse wears sage scrubs with a clipped badge and white sneakers. The Civilian wears a burgundy hoodie over a mountain print shirt, jeans and sneakers. The helper adjusts the arm and leg rings and torso seams to keep the UVs inside the new silhouettes. No separate actor logic, simulation, or dependencies were added.

## Verification

- PASS — Linux, Chromium canvas. Both 1,254 × 1,254 atlases loaded with transparent backgrounds. Sampled all UV vertices at 2 pixels inside opaque horizontal runs and sampled the inside of each front or back triangle at 45 barycentric points. Each sample had alpha above 238. The shared mesh's end caps bridging the separate front and rear islands were excluded from interior sampling.
- PASS — Run the following in the repository root with the lead's mesh integration. Each variant produced 96 frames, 1,636 vertices, 2,872 triangles and 1,309,592 bytes.
- NOT RUN — In-game rendering and gameplay verification are with the lead.

```sh
file web/solo/walkers/{nurse,civilian}.png
python3 -B - <<'PY'
from web.solo.farmhand import mesh
from struct import unpack_from
for name in ['nurse', 'civilian']:
    data = mesh(name)
    start, end = unpack_from('<2i', data, 100)
    count, = unpack_from('<i', data, 76)
    n, m = unpack_from('<2i', data, start+80)
    uv = start + unpack_from('<i', data, start+96)[0]
    assert end == len(data) and count == 96
    assert all(0 <= value <= 1 for i in range(n) for value in unpack_from('<2f', data, uv+i*8))
    print(name, count, n, m, len(data))
PY
```

## Art provenance

The built-in imagegen tool used web/solo/farmhand.png as the reference for both skins, with transparency enabled. Each final prompt combined the shared instruction and one character brief.

**Shared instruction**

Repaint both figures of the reference image as the same new adult zombie. This is a technical UV skin atlas for a 3D game. Preserve the exact reference composition, scale, square aspect, silhouette boundaries, arm angles, leg width, landmarks, pose, margins and transparent background, pixel-registered to the source. Front view on the left, matching rear view on the right. Hold the heads, eyes, elbows, hips, hands, knees and soles at their exact reference positions. Keep the same gritty matte hand painted game texture style, diffuse lighting, and color depth. Full bodies from crown to soles. No text, shadows, captions, scenery, extra elements, gore or logos.

**Nurse**

Replace the farmer entirely with a clearly female adult infected clinic nurse in her early forties, tired gaunt feminine features, lifeless cloudy eyes, dark circles, ash-olive mottled skin, branching purple infection veins in her neck and forearms, a few flyaway strands of dark brown hair tied into a small tight bun at back of head. She wears rumpled loose sage green teal V-neck medical scrubs, short sleeves, a small clipped hospital ID badge with a blue stripe at chest height, subtle faded rust colored stains and dirt on the fabric, matching roomy scrub pants, scuffed off-white orthopedic sneakers, bare dirty hands. No overalls, no straps, no plaid shirt, no work boots.

**Civilian**

Replace the farmer with a distinct adult Black man in his early thirties, short cropped coarse black hair, a trimmed black beard, a gaunt slack-jawed face with ghost-white cloudy eyes, dark grey-brown mottled infected skin, visible dark bruised infection veins at the neck. He wears ordinary small-town street clothes, a very recognizable faded burgundy-red zip hoodie left open over a dirty ivory graphic tee without lettering, the hood gathered at his back, sleeves pushed up to elbows, faded light blue straight-cut jeans with a ragged rip over the knee and muted charcoal street sneakers with off-white rubber soles. Bare dirty hands. No workwear, no straps, no overalls, no boots.
