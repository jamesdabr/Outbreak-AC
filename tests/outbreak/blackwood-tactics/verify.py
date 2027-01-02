"""Check the follow-up runs against the original rescue and endgame samples."""
from collections import Counter
import json
from pathlib import Path
from runpy import run_path
import sys

finale = run_path(str(Path(__file__).resolve().parents[1]/'blackwood-combat/finale-report.py'))


def read(folder, name):
    rows = {}
    for line in (folder/f'{name}.jsonl').read_text().splitlines():
        r = json.loads(line)
        if name == 'finale' and r['variant'] != 'both':
            continue
        key = r['case'], r['seed']
        if key in rows:
            raise ValueError(f'Duplicate row in {name} for {key}')
        rows[key] = r
    return rows


def rescues(folder):
    original = previous = read(folder, 'aid')
    if len(original) != 240:
        raise ValueError('Expected 30 layouts with 8 seeds')
    last = 0
    for seconds, name in [(10, 'aid'), (30, 'extended'), (60, 'bleed')]:
        rows = read(folder, name)
        if original.keys() != rows.keys():
            raise ValueError(f'Missing or additional cases in {name}')
        for key, row in rows.items():
            if last and [c for c in row['changes'] if c['ms'] <= last] != previous[key]['changes']:
                raise ValueError(f'Changed decision history at {key} in {name}')
            for a, b in zip(previous[key]['patients'], row['patients'], strict=True):
                if a['id'] != b['id'] or b['holdMoveTicks'] or (a['ended'] is not None and a != b):
                    raise ValueError(f'Changed patient or movement during a hold at {key} in {name}')
        assisted = [r for r in rows.values() if r['helpers']]
        people = [p for r in assisted for p in r['patients']]
        print(folder.name, seconds, 'seconds', len(people), 'initial downs',
              dict(sorted(Counter(p['outcome'] for p in people).items())),
              sum(r['rescuedStanding'] for r in assisted), 'revived and standing at end')
        previous, last = rows, seconds*1000


def endgames(folder):
    main, extra = read(folder, 'finale'), read(folder, 'fresh')
    if len(main) != 60 or set(extra) != {(case, seed) for case, _ in main for seed in range(60, 84)}:
        raise ValueError('Expected the 5 original layouts and 24 additional seeds')
    if main.keys() & extra.keys():
        raise ValueError('Overlapping seeds')
    for key, r in extra.items():
        if (r['variant'] != 'both' or r['percent'] or len(r['sites']) != 1 or
                r['winners'] != len(r['extracted']) or r['winners'] > r['seats']):
            raise ValueError(f'Unexpected treatment or boarding count at {key}')
    return main | extra


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit('Usage: verify.py BEFORE AFTER')
    before, after = map(Path, sys.argv[1:])
    for folder in (before, after):
        rescues(folder)
    left, right = endgames(before), endgames(after)
    if left.keys() != right.keys():
        raise ValueError('Endgame keys differ')
    for key in left:
        for field in (*finale['CONTROLS'], 'sites'):
            if left[key][field] != right[key][field]:
                raise ValueError(f'Different starting {field} at {key}')
    a, b = (finale['stats'](list(rows.values())) for rows in (left, right))
    print('\n| Predator and Apex with normal gait | Before | After |\n|---|---:|---:|')
    for name in a:
        if name != 'Headless ms per tick':
            print(f'| {name} | {a[name]} | {b[name]} |')
