# Blackwood Command radio handoff

Lead, owner-directed browser Solo work under the standing ticket override, base 84123e43. Existing .gitignore edits and four unrelated question notes excluded. Files in web/solo include radio.js, radio-scenarios.cjs, radio/*.ogg, index.html, music.js, serve.py and README.md. The containing commit records the patch.

## Acceptance evidence

- PASS on Linux with headless Chromium. Ran ./play-browser.sh equivalent local serving against the existing browser build. An unmodified 16-player match started the 9.52s Gather recording. The ducking state turned on then off, and the subtitle cleared. Checked the HUD again after moving the pointer capture hint away from captions. All eight files decoded, matched caption durations within 5ms and had signal without clipping. Verified saved volume after reload.
- PASS with node web/solo/radio-scenarios.cjs covering eight calls, repeats, defense interruption, muted captions, extraction and round end with simulated timers. PASS with node web/solo/music-scenarios.cjs and node web/solo/director-scenarios.cjs.

## Implementation status

Solo now plays locally generated synthetic recordings with static, clicks, timed subtitles and independent volume. The final warning says “We're pulling out” because boarding may still be locked. A full real-time match, subjective listening on Mac and late-match organic timing were not tested.

## Integration and questions

Uses the existing exit mask, Director offer and game clock. No new runtime dependencies, network messages or changes to balance. Run ./play-browser.sh and choose Play solo. Settings → Radio volume at zero preserves captions without lowering the score.
