# Blackwood Solo playtest follow-up

- Lead Codex, owner-directed solo playtest on 6a9f1e46. No ticket or phase status changed.
- Preserved existing .gitignore and notes/questions edits.
- Local changes in source/src/{outbreaksolo.h,soloinfected.h,worldocull.cpp} and web/solo/{README.md,build.py,farmhand.py,index.html}.

## Acceptance evidence

- PASS on Linux with Emscripten and headless Chromium. Built the browser client, extracted the playtest ZIP and launched with bash Play.command. Blackwood reached Gather.
- PASS for node web/solo/director-scenarios.cjs (20 scenarios and 1456 population combinations) and git diff --check.
- Staged checks only. In a separate preview build set three Farmhand death animation start times to 0, 520 and 1040 ms before the render time. See app_notes/playtest/Walker-fall.png. In the packaged build dispatched a synthetic error event with WebAssembly.RuntimeError and checked the report for stack, position, clock and weapon.
- NOT RUN on macOS or through an actual player kill in the final build.

## Implementation status

Fatal hits cancel attacks and retain the actor for four seconds to show death. All six Walker models gain a collapse clip. Browser visibility rays check grid bounds. Crash reports are saved locally on request. No new dependencies.

## Integration and questions

The original mid-round fault remains unconfirmed. An accelerated round on the prior build reached results without reproducing it. If the updated build stops, select Save crash report and use the stack to locate the fault.
