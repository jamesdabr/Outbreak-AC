"""Compare matched focused runs. Each row represents one starting case across the supplied seeds."""
from collections import defaultdict
import json
from pathlib import Path
from statistics import median
import sys


def read(path):
    cases = defaultdict(dict)
    for line in Path(path).read_text().splitlines():
        row = json.loads(line)
        name = row.get('scenario') or row['case']
        key = (row['seed'], row.get('style'))
        if key in cases[name]:
            raise ValueError(f'Duplicate case {name} {key}')
        cases[name][key] = row
    if not cases:
        raise ValueError(f'No cases in {path}')
    return cases


def summary(rows):
    def total(k):
        return sum(r[k] for r in rows)

    def mid(times):
        values = [t for t in times if t is not None and t >= 0]
        return str(round(median(values), 1)) if values else '–'

    first = rows[0]
    if 'avg_gap' in first:
        mean = sum(r['avg_gap']*r['samples'] for r in rows)/total('samples')
        return (f"gap {mean:.1f}, max {max(r['max_gap'] for r in rows):.1f}, "
                f"far {total('far')/total('samples'):.1%}, recovered {total('recovered')}/{total('splits')}, "
                f"blocked {total('blocked_steps')}, damage {total('damage')}")
    if 'recognized_ms' in first:
        stages = [sum(r[k] >= 0 for r in rows) for k in
                  ('recognized_ms', 'assigned_ms', 'reached_ms', 'started_ms', 'completed_ms')]
        return (f"seen/assigned/reached/started/saved {'/'.join(map(str, stages))}, "
                f"interruptions {total('interruptions')}, conflicts {total('conflict_ticks')}, "
                f"helper HP lost {total('helper_damage')}")
    if 'patients' in first:
        people = [p for r in rows for p in r['patients']]
        deaths = [p for p in people if p['outcome'] in ('infected', 'rifle', 'bleed', 'wipe')]
        return (f"saved {sum(p['outcome']=='revived' for p in people)}/{len(people)}, "
                f"deaths {len(deaths)}, median fatal ms {mid(p['elapsed'] for p in deaths)}, "
                f"queued HP {sum(p['committedDamage'] for p in people)}, guard HP dealt to helper {total('guardDamage')}")
    if 'items' in first:
        people = [p for r in rows for p in r['players']]
        return (f"loaded {sum(p['loadedAt'] is not None for p in people)}/{len(people)}, "
                f"median observed dry ms {mid(p['unarmedMs'] for p in people)}, "
                f"skips {sum(len(p['skips']) for p in people)}, deaths {sum(p['death'] is not None for p in people)}")
    if 'attempts' in first:
        return (f"landed {total('landed')}/{total('attempts')}, HP {total('hp')} + pack {total('packHp')}, "
                f"redirects {total('redirects')}, held ms {total('heldMs')}, rounds {total('shots')}")
    if 'survival' in first:
        if first['case'] == 'opening':
            times = [t for r in rows for q in r['squads'] for t in q['armed'].values()]
            return (f"armed by 10 s {sum(t<=10000 for t in times)}/{total('players')}, "
                    f"first-minute wipes {sum(bool(r['wipes']) and r['wipes'][0][0]<=60000 for r in rows)} rooms")
        return (f"entrants {total('entrants')}, seats {total('winners')}/{total('seats')}, "
                f"most deaths in 5 s {max(r['peakLoss5s'] for r in rows)}")
    raise ValueError('Use compare.py for complete rooms')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit('usage: focused.py BEFORE/SUITE.jsonl AFTER/SUITE.jsonl')
    a, b = map(read, sys.argv[1:])
    if a.keys() != b.keys() or any(a[n].keys() != b[n].keys() for n in a):
        raise ValueError('Cases, seeds and styles must match')
    print('| Case | Trials per version | Before | After |\n|---|---:|---|---|')
    for n in a:
        print(f'| {n} | {len(a[n])} | {summary(list(a[n].values()))} | {summary(list(b[n].values()))} |')
