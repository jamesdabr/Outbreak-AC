"""Check matched extraction windows and summarize one or two headless runs."""
import argparse
from collections import Counter
import json
from pathlib import Path
from statistics import mean, median

LEADS = (90, 60, 30, 15, 5, 0)
INPUTS = ('start', 'teams', 'players', 'roster', 'sites', 'walkers', 'patient')


def read(path, minimum):
    rows = {}
    for line in path.read_text().splitlines():
        r = json.loads(line)
        if r['seed'] < minimum:
            continue
        k = r['case'], r['seed'], r['lead']
        if k in rows:
            raise ValueError(f'duplicate {k}')
        rows[k] = r
        board = r['board']
        if not 0 <= r['contested'] <= r['occupancy'] <= (board if board is not None else r['elapsed']):
            raise ValueError(f'bad defense intervals {k}')
        if not 0 <= len(r['extracted']) == r['winners'] <= r['seats']:
            raise ValueError(f'bad seat count {k}')
        if (board is None and r['winners']) or (board is not None and board < r['lead']*1000):
            raise ValueError(f'early boarding {k}')
        if not r['lead'] and board != 0:
            raise ValueError(f'boarding did not start open {k}')
        if r['runners'] and r['case'] != 'runners':
            raise ValueError(f'gait changed in a control {k}')
        if r['apexAt'] is not None and r['case'] not in ('apex', 'both', 'apex-aid'):
            raise ValueError(f'Apex in a control {k}')
    if not rows:
        raise ValueError(f'no selected rows in {path}')
    for case in {k[0] for k in rows}:
        for seed in {k[1] for k in rows}:
            base = rows[case, seed, 0]
            leads = LEADS[1:] if case == 'last-aid' else LEADS
            for lead in leads:
                r = rows[case, seed, lead]
                if any(r[f] != base[f] for f in ('roster', 'walkers', 'patient')):
                    raise ValueError(f'changed roster or crowd for {case}, seed {seed}, lead {lead}')
                if case in ('runners', 'predator', 'apex', 'both') and ('crossfire', seed, lead) in rows:
                    ref = rows['crossfire', seed, lead]
                    if r['roster'] != ref['roster'] or r['walkers'] != ref['walkers']:
                        raise ValueError(f'unpaired crossfire {case}, seed {seed}, lead {lead}')
    return rows


def summarize(rows):
    def total(field):
        return sum(r[field] for r in rows)

    def count(field):
        return sum(len(r[field]) for r in rows)

    lag = [(r['board'] - r['lead']*1000)/1000 for r in rows if r['board'] is not None]
    missed = sum(len(set(r['missed']) & set(r['standing'])) for r in rows if r['winners'] < r['seats'])
    return (f"{len(rows):4} {total('winners'):4}/{total('seats'):<4}"
            f" {total('survivingTeams'):4}/{total('teams'):<4} {count('revives'):4}"
            f" {missed:5} {total('collapse'):4} {count('returned'):4}/{count('away'):<4}"
            f" {total('contested')/len(rows)/1000:5.1f}"
            f" {sum(t>0 for t in lag):4} {mean(lag) if lag else 0:5.2f}")


def report(data):
    print('Case              runs  seats      squads    aid  miss loss  return  ring s late lag s')
    for name in sorted({k[0] for k in data}):
        print(f'{name:17}', summarize([v for k, v in data.items() if k[0] == name]))
    rows = list(data.values())
    print(f'{"All":17}', summarize(rows))
    for lead in LEADS:
        group = [v for v in rows if v['lead'] == lead and v['case'] != 'last-aid']
        if group:
            print(f'{str(lead)+"s":17}', summarize(group))
    deaths = Counter(e[3] for r in rows for e in r['losses'])
    print('Deaths', dict(sorted(deaths.items())))
    print('No board / opened but empty / no qualifiers',
          sum(r['board'] is None for r in rows),
          sum(r['board'] is not None and not r['extracted'] for r in rows),
          sum(not r['seats'] for r in rows))
    print('On site at boarding but left behind, including deaths and full exits', sum(len(r['missed']) for r in rows))
    print('Long non-return PvP aims / all aims / boarding aims',
          *(sum(r[f] for r in rows) for f in ('openingAims', 'aims', 'boardAims')))
    print('Follower samples beyond 42 / all, sight breaks, fallback starts, dry / standing samples',
          *(sum(r[f] for r in rows) for f in ('far', 'followers', 'breaks', 'fallbacks', 'dry', 'positions')))
    print('Actual Apex admissions / rooms enabling Apex, runner bursts / rooms enabling bursts',
          sum(r['apexAt'] is not None for r in rows), sum(r['case'] in ('apex','both','apex-aid') for r in rows),
          sum(len(r['runners']) for r in rows), sum(r['case']=='runners' for r in rows))
    for case in ('inside', 'outside', 'apex-aid', 'last-aid'):
        for leads in ([90], [60, 30, 15, 5], [0]):
            group = [r for r in rows if r['case']==case and r['lead'] in leads]
            if not group:
                continue
            aided = sum(any(p == r['patient'] for _, _, p in r['revives']) for r in group)
            assigned = sum(any(p==r['patient'] and flag==0 for _, _, p, flag in r['rescues']) for r in group)
            guards = sum(sum(p==r['patient'] and flag==2 for _, _, p, flag in r['rescues']) for r in group)
            lag = [r['board']-r['lead']*1000 for r in group if r['board'] is not None]
            print(case, leads, f'assigned {assigned}, guards {guards}, saved {aided}/{len(group)}, '
                  f'delayed {sum(d>0 for d in lag)}/{len(lag)}, median extra {median(lag) if lag else None} ms, '
                  f'boarded {sum(r["winners"] for r in group)}')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('before', type=Path)
    p.add_argument('after', nargs='?', type=Path)
    p.add_argument('--min-seed', type=int, default=0)
    p.add_argument('--case')
    args = p.parse_args()
    before = read(args.before, args.min_seed)
    after = read(args.after, args.min_seed) if args.after else None
    if after:
        if before.keys() != after.keys():
            raise ValueError('unmatched case, seed or lead')
        for k, r in before.items():
            if any(after[k][f] != r[f] for f in INPUTS):
                raise ValueError(f'changed starting conditions {k}')
    for name, data in [('Before', before), ('After', after)]:
        if not data:
            continue
        selected = {k:v for k, v in data.items() if not args.case or k[0]==args.case}
        if not selected:
            p.error('no matching case')
        print(name)
        report(selected)
    if after:
        delta = [after[k]['winners']-r['winners'] for k,r in before.items() if not args.case or k[0]==args.case]
        print('Rooms boarding more / same / fewer', sum(d>0 for d in delta), delta.count(0), sum(d<0 for d in delta))


if __name__ == '__main__':
    main()
