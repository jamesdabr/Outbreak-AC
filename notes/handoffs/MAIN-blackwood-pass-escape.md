# Blackwood embankment escape paths

- Codex in the coordinating chat, owner-directed Blackwood map repair under the standing Solo ticket override. No ticket or contract changes.
- Based on `2859cb53`. Preserved the unrelated launcher, deployment, supply test, ignore, README and note edits.
- Changed `web/solo/checkpoint.py`, added `web/solo/checkpoint_passes_test.py` and this handoff.

## Implemented

The roads between B and A left a 40 × 47 hollow completely surrounded by walls at least six units high. The same generator produced a 32 × 47 hollow between A and C. Each now has two staggered, level dirt openings, 12 units wide. The northern opening leads to the dirt track and the southern opening leads to the highway. The generator rebuilds navigation and the overhead map from the repaired terrain.

## Acceptance evidence

- PASS with `python3 -B web/solo/checkpoint_passes_test.py`. Both cases failed on the original geometry. The test follows the generated clearance-checked routes from inside each hollow to both roads and forbids detours outside its banks.
- PASS comparing the generator against the base commit. Only the four dirt strips changed. Of the 432 surface cells, 48 changed height. All 2,115 map entities, blocked positions, trees and building records were identical. A four-neighbor scan of level, unblocked ground found three components before and one afterward. This scan alone does not model the player collision radius.
- PASS building the browser game with Emscripten 7 on Linux x86_64 using the base revision of the build script and the repaired map generator. The browser movement fixture uses a byte-identical game.data pack. It places the player inside each hollow, then drives ordinary W input in headless Chromium. Test-only placement and position reporting are excluded from the shipped build.

## Reproduction and limitations

Start Blackwood Solo with `./play-browser.sh`. From the B–A grass hollow, walk north at x=402 or south at x=422. For A–C use x=602 north or x=614 south. The openings cross y=480 and y=528 respectively. No jump or crouch is needed. Local before and after evidence is in `/tmp/obweb/passold.out`, `passnew.out`, `passold.png` and `passnew.png`. No full Mac round was run.
