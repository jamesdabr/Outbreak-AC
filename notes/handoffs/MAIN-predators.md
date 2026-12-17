# Blackwood Predator previews

- Worker — Codex with three owner-requested subagents for [Screamer](MAIN-screamer.md), [Brute](MAIN-brute.md) and [Apex](MAIN-apex.md)
- Scope — Browser character previews under the owner's standing override. No P4 or T011 acceptance and no contract changes.
- Base — 89562caa. The unrelated .gitignore edit and three existing question notes remain untouched.
- Patch — Commit containing this handoff
- Files — Browser selectors, actors, collision, effects and gun hits in source/src/{browser_map_profile.h,main.cpp,predator.h,outbreaksolo.h,clientgame.cpp,rendergl.cpp,rendermodel.cpp,weapon.cpp}. Build, anchors, shared rig, art, UI and instructions in web/solo/{build.py,checkpoint.py,farmhand.py,apex.py,apex.png,brute.py,brute.png,screamer.py,screamer.png,index.html,README.md}. This note, the three linked asset notes and [lineup capture](MAIN-predators.png).

## Implementation status

Each local encounter adds one target after selecting a walkthrough. Two pre-existing Walker actors respond to the Screamer's call. A throat hit can interrupt the windup. A temporary pool slows the player. The Brute commits to a straight charge and takes extra damage while stunned by an obstacle. The Apex at Highway Gate telegraphs its slam with a red ring. Both heavy attacks impart velocity through player physics. The three new actors use temporary hit counts and body cylinders. Settings can mute the synthesized cues independently of the visual warnings.

The isolated previews simulate an extraction threat. No survivor health loss, attacking escort AI, Director decisions, random Apex events, team targeting, multiplayer integration or changes to normal matches. No new dependencies.

## Verification and reproduction

Run `./play-browser.sh` and select Blackwood. Under Walkthrough start choose a preview, select **Walk through the map without CPUs** and click the game. Press Esc and return to the menu between trials.

- PASS on Linux x86_64 with Emscripten and headless Chromium. All four Predators appear in the lineup. The three new passive views rendered from three angles.
- PASS for the packaged assets. The menu contains one entry for every generated start. The MD3s and PNGs in the bundle match all ten local characters. The three new rigs contain 456 frames in total.
- PASS in the Screamer encounter. Stand still for the Walker call and the spit. The pool triggers the acid warning. In a second run, shoot the throat during intake to interrupt the call. The first hit reduced health from five to three.
- PASS for knockback in both heavy encounters. Wait at the starting point for the charge or slam and observe movement away from the attacker.
- PASS for defeat of all three targets. In the Brute and Apex runs the headless browser produced large camera turns during repeated mouse clicks. Filtering mousemove in the test harness and firing crouched bursts verified 8 and 16 registered hits respectively. No game input behavior was changed for the check. Web Audio started one cue for the scream, one for the charge and two for the Apex roar and impact.
- NOT RUN on macOS or in multiplayer. No audio quality, hardware performance or full-round claims.

To check the local package, set GAME_DATA to the launcher's game.data path and run

```sh
python3 -B - "$GAME_DATA" <<'PY'
from web.solo.farmhand import mesh, skin_path, VARIANTS, PREDATORS
from web.solo.checkpoint import WALKS
from pathlib import Path
from struct import unpack_from
import re,sys
data=Path(sys.argv[1]).read_bytes()
html=Path('web/solo/index.html').read_text().split('<select id="site">')[1].split('</select>')[0]
assert sorted(map(int,re.findall(r'<option value="(\d+)"',html)))==list(range(len(WALKS)))
for name in (*VARIANTS,*PREDATORS):
    m=mesh(name)
    frames,=unpack_from('<i',m,76)
    assert frames== (168 if name in ('screamer','stalker') else 144 if name in ('apex','brute') else 96)
    assert m in data and skin_path(name).read_bytes() in data, name
    print(name,frames,len(m))
PY
```
