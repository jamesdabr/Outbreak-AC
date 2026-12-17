# Farmhand Walker skin preview

- Owner request — Build one Walker and show the skin. Codex in the owner chat, browser solo preview only, base 95366319. No ticket status changes. Three untracked question notes preserved.
- Files — source/src/{browser_map_profile.h,main.cpp,rendergl.cpp,rendermodel.cpp}, web/solo/{build.py,checkpoint.py,farmhand.png,farmhand.py,index.html,README.md}, this note and [the Chromium capture](MAIN-farmhand-preview.png). Patch reference is the commit containing this note.

## Implementation and verification

The original generated two-view texture depicts the Blackwood farmhand. A procedural single-frame MD3 has 1,636 vertices including UV seams and 2,872 triangles. Its three preview draws consume no player slots. This is a static visual reference with no simulation, movement, hit detection, combat or Director integration. Normal matches keep their existing characters.

- PASS — Linux x86_64, Emscripten 7.0.0, headless Chromium. Run `./play-browser.sh --no-open`, open the printed address and select Blackwood, Walker · Farmhand, then the walkthrough button. The camera opens at the dairy yard. The capture shows the angled, front and back views with the original skin applied. Checked MD3 lengths, triangle indices and UV bounds.
- NOT RUN — Mac hardware and a complete solo match. No new dependencies. The launcher includes both the skin and generator in its cache check.
