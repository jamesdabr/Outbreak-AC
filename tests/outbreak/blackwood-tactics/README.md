# Blackwood Solo CPU tactics

Start with [the findings](RESULTS.md). The three investigations use the same embedded Blackwood server and client as [the combat study](../blackwood-combat/README.md). The focused runs start from controlled positions. The full rounds start at spawn with the ordinary Director, loot, travel, seat calculation and infected enabled. They run headlessly in Node using 50 ms of game time per tick.

| Lab | Question | Evidence |
|---|---|---|
| [Squad response](response.md) | When should this squad hold, flee or return? | Actual paths and goals, visible pursuers, time to contact, cover, splits and new attacks |
| [Field rescue](aid.md) | Can the patient reach safety without breaking assistance? | First down, assignments, rejected patients, aid holds, injuries, cover and outcome |
| [Boarding](deadline.md) | When can defenders afford to leave or keep fighting? | Defense clock, guard duty, rival decisions, ring departures and returns, deaths and boarding |

All three use the current gameplay sources at build time. The fixture supplies starting conditions and controlled pressure changes. The extra samples, explicit running bursts and forced encounters exist only in these experiments. The full-round lab never activates a runner experiment. Matching starts do not force the subsequent trajectories to stay the same.

## Reproduce one build

Run from the repository root in Bash with the [gameplay lab prerequisites](../blackwood-gameplay/README.md). Keep the same harness for both builds, including the tests added for this study. Use separate build folders and object caches. The baseline here is the working gameplay source immediately after the previous combat study. To reconstruct the two source trees from the evidence archive, start with separate clean copies of revision `10ed582b50fe481353c07f3c6888feff22e71b71`. Overlay the archived tests, apply `prior-gameplay.patch` to both with `git apply`, then apply `tactics.patch` to the candidate only. The native checks for the new behavior run on the candidate.

```bash
set -e
t=tests/outbreak/blackwood-tactics
c=tests/outbreak/blackwood-combat
g=tests/outbreak/blackwood-gameplay
out=/tmp/tactics-before  # Use /tmp/tactics-after for the candidate
seeds=0,1,2,3,40,41,42,43
for suite in response aid deadline
do
    python3 -B "$c/study.py" "$suite" --out "$out" --seeds "$seeds" --jobs 3
done
for span in 30 60
do
    name=extended
    if [ "$span" = 60 ]; then name=bleed; fi
    for seed in 0 1 2 3 40 41 42 43
    do
        node "$t/aid.cjs" "$out/aid" "$seed" '' "$span"
    done > "$out/$name.jsonl"
done
python3 -B "$g/run.py" downed --out "$out" --seeds 0,1,2,3,4,5,40,41,42,43,44,45,46,47 --jobs 3
python3 -B "$c/study.py" finale --out "$out" --seeds 0,1,2,3,4,5,40,41,42,43,44,45 --jobs 3
for seed in {60..83}
do
    node "$c/finale.cjs" "$out/finale" "$seed"
done > "$out/extra-arms.jsonl"
python3 -c 'import json,sys
for line in sys.stdin:
    if json.loads(line)["variant"] == "both":
        print(line, end="")' < "$out/extra-arms.jsonl" > "$out/fresh.jsonl"
python3 -B "$g/run.py" match --matrix --out "$out" --jobs 3
python3 -B "$t/rooms.py" "$out" --jobs 3
cat "$out/match.jsonl" "$out/reserve.jsonl" > "$out/full.jsonl"
```

The extra seeds need only the ordinary-gait Predator and Apex arm. The original batch restricted the variant list to that arm for speed. The command above runs all six and keeps just that arm. Each scene starts a fresh module. Timings vary with load.

## Compare both builds

Run these after completing both batches. The serial replay uses each saved build in turn and checks map and route bytes, then compares every match field apart from timing against the original parallel observation. Run it with the machine otherwise idle. For an archived run the JSON reports can be regenerated without compiling or replaying any matches.

```bash
before=/tmp/tactics-before
after=/tmp/tactics-after
python3 -B "$t/rooms.py" "$before" --replay-with "$after"
python3 -B "$t/response-report.py" "$before/response.jsonl" "$after/response.jsonl"
for name in aid extended bleed
do
    python3 -B "$t/aid-report.py" "$before/$name.jsonl" "$after/$name.jsonl"
done
python3 -B "$t/deadline-report.py" "$before/deadline.jsonl" "$after/deadline.jsonl"
python3 -B "$g/focused.py" "$before/downed.jsonl" "$after/downed.jsonl"
python3 -B "$c/finale-report.py" "$before/finale.jsonl" "$after/finale.jsonl"
python3 -B "$t/verify.py" "$before" "$after"
for name in full serial
do
    python3 -B "$g/compare.py" "$before/$name.jsonl" "$after/$name.jsonl"
done
python3 -B tests/outbreak/blackwood-decisions/run.py --encounters --coordination --out /tmp/tactics-native
```

The follow-up check compares each rescue's earlier decision history against the start of its longer run. It also checks that a resolved patient's first outcome remains the same, that accepted aid has no crawl input, and that the additional endgames have matching placements, teams, seat offers and equipment. The three rescue windows are repeated observations of the same cases. Count each patient only once at each time.
