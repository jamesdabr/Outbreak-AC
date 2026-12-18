# Blackwood Solo soundtrack

- Codex, owner-directed browser solo work following 8b759aa7. No ticket, contract or phase edits.
- Preserved pre-existing .gitignore changes and four question notes.
- Changed web/solo/{index.html,music.js,music-scenarios.cjs,serve.py,README.md} and web/solo/score/{render.cjs,Blackwood-preview.mp3,*.ogg}.

## Implementation status

Eleven original synthesized stereo tracks cover the menu, Gather, pursuit, horde, four individual Predators, Make the Run, extraction and death. No external samples. The browser streams files from the local launcher on demand and caches two decoded buffers. Settings allows track selection and saves volume in the browser. A seven-second hold reduces rapid changes when enemies move out of range. The Apex entrance has a short break in the music. Death plays once.

## Acceptance evidence

- PASS in headless Chromium on Linux with the production browser bundle. Launch ./play-browser.sh, open Settings and select each track under Preview soundtrack. All eleven decoded with nonzero samples, ten looped, and the death track played once. Reload retained a test volume of 25%. Play solo opened the HUD in Gather with the 80-second track running.
- PASS using synthetic Director snapshots in Chromium. Observed menu, Gather, pursuit, horde, Apex and death in sequence, including the short hold after the horde, the 1.05-second Apex start delay and a single death cue across repeated reports.
- PASS via node web/solo/music-scenarios.cjs and node web/solo/director-scenarios.cjs. The MP3 sampler decodes to 79 seconds. The separate local MP3 archive contains all eleven tracks.

## Integration and questions

No game install dependencies added. Only optional offline score rendering needs Node and FFmpeg with libvorbis. This work covers the score. Standard engine sound effects remain disabled. Listening on macOS hardware and a full round mix review remain unverified.
