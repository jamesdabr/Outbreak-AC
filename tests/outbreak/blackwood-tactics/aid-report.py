"""Summarize focused Blackwood casualty and rescue trials with paired inputs."""
import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
from statistics import mean, median


def load(path):
    rows = defaultdict(dict)
    for line in path.read_text().splitlines():
        row = json.loads(line)
        name, seed = row['case'], row['seed']
        if seed in rows[name]:
            raise ValueError(f'{path} repeats {name} seed {seed}')
        rows[name][seed] = row
    if not rows or len({frozenset(group) for group in rows.values()}) != 1:
        raise ValueError(f'{path} needs the same seeds in each case')
    return rows


def patients(group):
    return [p for r in group for p in r['patients']]


def seconds(values):
    present = [ms for ms in values if ms is not None]
    return f'{median(present)/1000:.2f}' if present else '–'


def summarize(group):
    pp = patients(group)
    times = [seconds(p[key] for p in pp) for key in ('recognized', 'reached', 'started')]
    assigned, started = [sum(p[key] is not None for p in pp) for key in ('assigned', 'started')]
    done = sum(p['outcome']=='revived' for p in pp)
    losses = sum(p['outcome'] not in ('revived', 'censored') for p in pp)
    pending = len(pp)-done-losses
    observed = seconds(p['exposure'] for p in pp)
    distance = mean(p['path'] for p in pp)
    damage = mean(p['damage'] for p in pp)
    interrupted = sum(bool(p['interruptions']) for p in pp)
    lost = sum(r['helperDeaths'] for r in group)
    helpers = sum(len(r['helpers']) for r in group)
    standing = sum(r['standing'] for r in group)
    up = sum(r['rescuedStanding'] for r in group)
    return (f'{assigned}/{started}/{done} of {len(pp)}', f'{losses}/{pending}', '/'.join(times),
            f'{observed}', f'{distance:.1f}', f'{damage:.1f}', str(interrupted),
            f'{helpers-lost}/{helpers}' if helpers else '–', f'{standing}/{helpers+len(pp)}', f'{up}/{done}' if done else '–')


def print_rows(rows, label):
    print(f'\n## {label}\n')
    print('| Case | Assigned/started/revived | Lost/pending | Recognized/reach/start s | Down s | Path | HP lost | Broken holds¹ | Helpers alive | Squad up | Revived still up |')
    print('|---|'+'---:|'*10)
    for name, group in rows.items():
        print('| '+' | '.join([name, *summarize(group.values())])+' |')
    print('\n¹ Patients with at least one interrupted hold. Times are medians of observed events. '
          'Down time ends at the first revive, death or observation limit. Path and HP lost are means.')
    all_rows = [r for group in rows.values() for r in group.values() if r['helpers']]
    if all_rows:
        pp = patients(all_rows)
        reasons = Counter(i[2] for p in pp for i in p['interruptions'])
        print('\nAcross rooms with CPU helpers')
        print(' *', len(pp), 'patients,', sum(p['assigned'] is not None for p in pp), 'assigned,',
              sum(p['starts']>0 for p in pp), 'started,', sum(p['outcome']=='revived' for p in pp), 'revived,',
              sum(p['outcome']=='censored' for p in pp), 'unresolved')
        print(' *', sum(p['guards'] for p in pp), 'guard assignments,', sum(r['guardShots'] for r in all_rows),
              'cover rounds,', sum(r['guardHits'] for r in all_rows), 'cover hits,',
              sum(r['intercepts'] for r in all_rows), 'infected killed while a patient was down')
        print(' *', sum(p['cancels'] for p in pp), 'canceled assignments,', sum(p['holdMoveTicks'] for p in pp),
              'ticks with movement input during accepted aid')
        print(' *', sum(r['helperDowns'] for r in all_rows), 'helper downs,',
              sum(r['helperDeaths'] for r in all_rows), 'helper deaths')
        print(' * Interrupted holds by observed context', dict(sorted(reasons.items())))
    print('\n| Case | Moved >0.5 | Net toward initial helper | Net away from east threat | Behind cover | Peak step |')
    print('|---|---:|---:|---:|---:|---:|')
    for name, group in rows.items():
        pp = patients(group.values())
        moved = sum(p['path']>.5 for p in pp)
        if not moved and name not in ('quiet','encircled','rifle-edge','rifle-crate','rifle-open'):
            continue
        single = all(len(r['helpers'])==len(r['patients'])==1 for r in group.values())
        toward = f"{mean(p['toward'] for p in pp):+.1f}" if single else '–'
        east = name not in ('quiet','approach','separated','two-down','two-down-one-helper','encircled')
        away = f"{mean(p['away'] for p in pp):+.1f}" if east else '–'
        cover = str(sum(p['coverAt'] is not None for p in pp)) if 'rifle' in name else '–'
        peak = max(p.get('maxStep',0) for p in pp)
        print(f'| {name} | {moved}/{len(pp)} | {toward} | {away} | {cover} | {peak:.3f} |')
    for test, control in [('isolated-walker', 'stationary-walker'), ('rifle-edge', 'stationary-edge')]:
        if {test, control} <= rows.keys():
            pairs = [(rows[test][seed]['patients'][0], rows[control][seed]['patients'][0]) for seed in rows[test]]
            saved = mean(b['damage']-a['damage'] for a,b in pairs)
            extra = mean(a['exposure']-b['exposure'] for a,b in pairs)
            print(f'\n{test} compared with a stationary human casualty, {len(pairs)} pairs, '
                  f'{saved:+.1f} HP saved and {extra/1000:+.2f} s downed survival on average within the observation window.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path, nargs='?')
    args = parser.parse_args()
    before = load(args.before)
    print_rows(before, 'Baseline')
    if not args.after:
        return
    after = load(args.after)
    if before.keys()!=after.keys():
        raise ValueError('mismatched cases')
    print_rows(after, 'Candidate')
    print('\n## Paired changes\n')
    print('| Case | Gained revives | Lost revives | HP saved per patient | Change in standing survivors |')
    print('|---|---:|---:|---:|---:|')
    for name, group in before.items():
        if group.keys()!=after[name].keys():
            raise ValueError(f'{name} has mismatched seeds')
        gained = lost = hp = standing = count = 0
        for seed, a in group.items():
            b = after[name][seed]
            if (any(a[key]!=b[key] for key in ('style','hold','helpers')) or
                [(p['id'],p['origin']) for p in a['patients']]!=[(p['id'],p['origin']) for p in b['patients']]):
                raise ValueError(f'{name} seed {seed} has mismatched setup')
            standing += b['standing']-a['standing']
            for x,y in zip(a['patients'],b['patients']):
                count += 1
                gained += x['outcome']!='revived' and y['outcome']=='revived'
                lost += x['outcome']=='revived' and y['outcome']!='revived'
                hp += x['damage']-y['damage']
        print(f'| {name} | {gained} | {lost} | {hp/count:+.1f} | {standing:+} |')


if __name__ == '__main__':
    main()
