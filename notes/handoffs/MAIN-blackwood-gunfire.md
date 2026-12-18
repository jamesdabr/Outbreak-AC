# Browser Solo gunfire

- Codex, owner-directed browser solo follow-up to 4098f690. No contract or ticket changes.
- Preserved unrelated .gitignore edits and four existing question notes.
- Changed source/src/weapon.cpp and web/solo/{index.html,music.js,gunfire.js,serve.py,README.md}.

## Implementation status

The existing weapon attack effect now plays the matching repository sample in browser Solo. Local gunshots play in the center. Incoming CPU shot effects pan relative to the local player’s yaw and fade to zero over 120 map units. A 16-voice remote limit leaves room for the local gun. Music and shots share a Web Audio context with separate saved volume controls. The local launcher serves only the six named weapon recordings. No new dependencies, gameplay changes or network messages.

## Acceptance evidence

- PASS on Linux with the repository Emscripten build and node web/solo/music-scenarios.cjs.
- PASS in Chromium with music muted. All six samples decoded. A test pistol shot produced a nonzero waveform after the limiter. Shots to the left and right panned to -0.9 and +0.9. A source at 125 units and a muted shot started no audio. Gunfire volume zero persisted on reload.

- PASS in a temporary Chromium build that equipped the local survivor and invoked the engine attack path once with a pistol and three times with the rifle. Observed 19 and 27 rounds left, one pistol sample, three rifle samples, and a separate CPU pistol shot about 24 units away. An earlier keyboard pickup fixture timed out before equipping the pistol. The controlled fixture bypassed pickup. Neither fixture ships.

## Integration and questions

Run ./play-browser.sh, set music to zero, leave gunfire at 65%, and start Blackwood Solo. Collect and equip a pistol or rifle, fire and listen for nearby CPU shots while turning. Other engine effects including reload and footsteps remain disabled. Mac hardware playback was not tested.
