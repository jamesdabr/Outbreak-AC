# Industrial Walker appearance variants

- Worker — industrial_walkers, assigned by the coordinating owner chat.
- Scope — MAIN-walker-industrial, browser preview assets only, under the owner’s ticket override. No changes to gameplay contracts or phase gates.
- Base — 15e7d01b with three untracked question notes preserved. Other workers own the integration and civic skins.
- Files — web/solo/walkers/{mechanic.png,soldier.png,railway.png,industrial.py} and this note. No staging, commit or push by this worker.

## Acceptance evidence

- PASS — Each original skin is a 1254 × 1254 RGBA PNG with corresponding front and rear A-poses. Check with `file web/solo/walkers/{mechanic,soldier,railway}.png`.
- PASS — Linux, Python 3.12 and headless Chromium. Generated all three MD3 buffers through `web.solo.farmhand.mesh(name)`. Read atlas alpha with Canvas getImageData. Checked each mesh's 1,636 UVs and 15 interior points per triangle whose vertices share a front or rear island. Sampled alpha was at least 248/255 after fitting the arm, hand and boot seams. To repeat, sample each UV at floor(1254 × coordinate), and interpolate each same-island triangle at positive integer barycentric weights summing to seven, divided by seven. Side caps connecting front and rear islands were excluded from the interpolation check.
- NOT RUN by this worker — game launch and in-engine presentation. The coordinating chat owns browser integration and runtime checks.

## Implementation and integration

Three skins share the animated mesh and existing movement logic through industrial.uv(name, part, side, rear, u, v), returning normalized texture coordinates. The Mechanic wears stained slate coveralls with a red stripe and one glove. The unarmed Soldier wears woodland camouflage, dog tags and a vest. The Railway Worker wears safety orange with crossed reflective bands. No new dependencies, game roles, simulations or gameplay tuning.

## Generation record

Built-in imagegen in transparent edit mode, using web/solo/farmhand.png as the sole reference. Each request combined the common opening, one subject description and the common ending below.

Repaint this exact game UV atlas for a new original adult zombie Walker. Keep the original two full bodies, preserve the exact silhouette coordinates and A-pose of the left and right views. Do not change the scale, height, width, hand positions, joint positions, leg separation, boot location or head alignment. Square transparent canvas. The left half MUST be straight-on front and the right half MUST be the back of the SAME character. Fill 98% of height as shown. Only replace the face, hair, skin and clothing as follows.

- mechanic.png — The Blackwood Motor Works mechanic. A bald middle-aged male with grey whiskers, hollow-cheeked skull and bright cloudy eyes, scuffed dirty scalp. Dress him in a ONE-PIECE muted slate blue-grey garage mechanic jumpsuit with two faded scarlet fabric piping stripes across the broad upper chest and shoulders, brass zip, stitched rectangular chest pockets, messily rolled cuffs below the elbows, straight trousers with black grease-stained knees, mud-smeared black safety boots. Motor oil streaks and old work grime on his clothes, dirty exposed pale infected arms. One single worn black work glove on his left hand (viewer right in front). No legible text or logos.
- soldier.png — An unarmed adult infected former checkpoint soldier with a dark brown complexion, shaved short black crew cut, milky white eyes, pale grey bruising and sallow sickened patches, slack jaw, visible dark veins on his temples and forearms. Worn olive-and-khaki woodland camouflage combat fatigues, rolled ragged sleeves, faded olive drab tactical vest with flat rectangular pouches and black webbing across chest and upper back, dark belt, small metal dog tags, cargo pants with worn knee patches, black combat boots. Bare head, bare hands, no helmet, no weapons, no flags, no text or logos.
- railway.png — An infected adult male Blackwood rail yard technician in his forties, pale grey-white face, cropped auburn hair and thick dark ginger beard, milky eyes, ashen discolored skin and dark veins on forearms. Grimy fluorescent safety orange hi-vis rail worker vest over a plain dark charcoal long-sleeved work shirt with sleeves rolled to elbows. Broad silver reflective stripes over both shoulders, two thick silver stripes around waist and a silver X on back. Torn navy charcoal cargo trousers with one silver reflective band on each shin, black and tan heavy work boots. Bare head, crooked bare hands, no helmet, no flags, no text or logos.

Match the grim, realistic hand-painted, matte game texture style, diffuse lighting and asymmetrical wear of the supplied UV texture. Both characters are the SAME infected zombie with clouded white eyes, open mouth and dark veins. No scenery, no floor, no cast shadows, no extra props, no weapons, no labels, no tall accessories. Maintain a transparent background.
