"""Check paired combat inputs and summarize accepted shots, cues and tracking."""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
from statistics import mean, median


def read(folder, suite):
    records = {}
    for line in (folder / f'{suite}.jsonl').read_text().splitlines():
        row = json.loads(line)
        key = tuple(row.get(k) for k in ('case', 'seed', 'mirror', 'swap', 'percent'))
        if key in records:
            raise ValueError(f'Duplicate {suite} {key}')
        records[key] = row
    if not records:
        raise ValueError(f'No {suite} observations')
    return records


def start(r):
    if 'mirror' in r:
        return [(p['id'], p['side'], p['gun'], p['origin']) for p in r['players']]
    if 'initialPlayers' in r:
        return r['actor'], r['wave'], r['initialPlayers'], r['trace'][0]
    return r['style'], r['size'], r['pack'], r['stalker'], r['selected']


def measures(data):
    people = [p for r in data['engage'].values() for p in r['players']]

    def total(*keys):
        return ' / '.join(str(sum(p[k] for p in people)) for k in keys)

    rotations = defaultdict(dict)
    for r in data['axes'].values():
        rotations[r['seed']][r['case']] = r['firstShotHit']
    if any(set(shots) != {'east', 'west', 'north', 'south'} for shots in rotations.values()):
        raise ValueError('Incomplete compass trial')
    shells = defaultdict(list)
    for r in data['axis'].values():
        if sum(p['pvpRounds'] for p in r['players']) != 1:
            raise ValueError('Expected one opening shell')
        shells[r['case']].append(sum(p.get('openingHp', 0) for p in r['players']))
    cues = Counter()
    for r in data['pvp'].values():
        if r['case'] != 'ambush':
            continue
        front, rear = sorted(r['players'], key=lambda p: p['side'])
        # The rear-facing observer has a chance to shoot without warning
        # only when its initial decision comes first.
        if (r['seed'] + rear['team']) % 3 < (r['seed'] + front['team']) % 3:
            cues['silent'] += 1
            cues['preempted'] += rear.get('firstShot', float('inf')) < front.get('firstShot', float('inf'))
        else:
            cues['alert'] += 1
            if 'firstShot' in front and 'firstShot' in rear:
                cues['answered'] += 0 < rear['firstShot'] - front['firstShot'] <= 100
    yield 'CPU lives / deaths', f"{len(people)} / {total('deaths')}"
    yield 'Hits / rounds / head hits', total('hits', 'shots', 'headHits')
    yield 'Kills / HP dealt / HP lost to infected', total('kills', 'dealt', 'received')
    yield 'Median first shot in ms when firing', median(p['firstShot'] for p in people if p['firstShot'] is not None)
    yield 'Non-nearest / multi-target shots', total('nonNearest', 'choices')
    yield 'Fallback shots / successful breaks', total('retreatShots', 'escaped')
    yield 'Seeds where rotation changed an opening hit', sum(len(set(a.values())) > 1 for a in rotations.values())
    yield 'Shotgun HP per first shell EW / NS', ' / '.join(f"{mean(shells['shotgun-'+d]):.2f}" for d in ('ew', 'ns'))
    yield 'Silent rear shots before a cue', f"{cues['preempted']}/{cues['silent']}"
    yield 'Reply within 100 ms when warned first', f"{cues['answered']}/{cues['alert']}"
    for case in ('stalker-hidden', 'stalker-beyond', 'stalker-visible'):
        ids = [r['first'] for r in data['track'].values() if r['case'] == case]
        yield case + ' chose nearer survivor', f'{ids.count(0)}/{len(ids)}'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    args = parser.parse_args()
    before, after = {}, {}
    for suite in ('engage', 'axes', 'pvp', 'axis', 'track', 'runners'):
        a, b = read(args.before, suite), read(args.after, suite)
        before[suite], after[suite] = a, b
        if a.keys() != b.keys() or any(start(a[k]) != start(b[k]) for k in a):
            raise ValueError(f'Unmatched {suite} inputs')
    print('| Measure | Before | After |\n|---|---:|---:|')
    results = dict(measures(after))
    for name, value in measures(before):
        print(f'| {name} | {value} | {results[name]} |')
    print('\nChanged pursuit records by case', dict(Counter(
        k[0] for k, r in before['track'].items() if after['track'][k] != r)))
