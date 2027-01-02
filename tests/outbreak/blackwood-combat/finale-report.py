"""Summarize complete six-way seeded finale experiments, optionally across builds."""
from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path
from statistics import mean, median


ARMS = ('standard', 'predator', 'apex', 'both', 'both10', 'both15')
CONTROLS = ('roster', 'walkers', 'teams', 'players', 'seats', 'predator')


def read(path, scene, minimum):
    trials = {}
    for line in path.read_text().splitlines():
        r = json.loads(line)
        if (scene and r['case'] != scene) or r['seed'] < minimum:
            continue
        key = r['case'], r['seed']
        rows = trials.setdefault(key, {})
        arm = r['variant']
        if arm in rows:
            raise ValueError(f'Duplicate {key} {arm}')
        if not 0 <= r['contested'] <= r['occupied'] <= (r['board'] or r['elapsed']):
            raise ValueError(f'Invalid defense intervals {key} {arm}')
        if r['winners'] != len(r['extracted']) or r['winners'] > r['seats']:
            raise ValueError(f'Invalid boarding counts {key} {arm}')
        if r['apexAt'] is not None and arm in ('standard', 'predator'):
            raise ValueError(f'Apex in a control {key} {arm}')
        if r['percent'] != {'both10': 10, 'both15': 15}.get(arm, 0):
            raise ValueError(f'Wrong starting gait mix {key} {arm}')
        if len(r['sites']) != int(arm == 'predator' or arm.startswith('both')):
            raise ValueError(f'Wrong Predator count {key} {arm}')
        rows[arm] = r
    if not trials:
        raise ValueError(f'No matching trials from {path}')
    for key, rows in trials.items():
        if set(rows) != set(ARMS):
            raise ValueError(f'Missing treatment or control for {key}')
        if any(r[k] != rows['standard'][k] for r in rows.values() for k in CONTROLS):
            raise ValueError(f'Unequal starts for {key}')
        if any(rows[arm]['sites'] != rows['predator']['sites'] for arm in ARMS if arm.startswith('both')):
            raise ValueError(f'Unequal Predator starts for {key}')
    return trials


def stats(rows):
    def total(k):
        return sum(r[k] for r in rows)

    def events(k):
        c = Counter()
        for r in rows:
            c.update(r[k])
        return c

    def survivors(t):
        # Include only defenses observed at this point. A short defense can
        # end in either success or failure well before a longer one.
        seen = [s[1]+s[2] for r in rows for s in r['timeline']
                if s[0] == t and t < (r['board'] or r['elapsed'])]
        return f'{mean(seen):.1f} ({len(seen)})' if seen else '–'

    def ratio(n, d):
        return f'{n}/{d} ({100*n/d:.1f}%)' if d else '–'

    def first_collapse(losses):
        # Start at the first death with at least three more within 5 s.
        # Include simultaneous deaths and count each room only once.
        for i, (t, _, _) in enumerate(losses):
            if i+3 < len(losses) and losses[i+3][0] <= t+5000:
                return [cause for at, _, cause in losses[i:] if at <= t+5000]
        return []

    boarded = [r for r in rows if r['board'] is not None]
    accepted = [r for r in rows if r['apexAt'] is not None]
    collapses = [first_collapse(r['losses']) for r in rows if r['peakLoss'] >= 4]
    hp, downs, deaths = map(events, ('hp', 'downs', 'deaths'))
    attempts, redirects = map(events, ('attempts', 'redirects'))
    pairs = sum(any(b[0]-a[0] <= 5000 and a[1] != b[1] for a, b in zip(r['wipes'], r['wipes'][1:]))
                for r in rows)
    return {
        'Rooms': len(rows),
        'Seats filled': ratio(total('winners'), total('seats')),
        'Nobody extracted': sum(r['winners'] == 0 for r in rows),
        'Boarding opened': len(boarded),
        'Alive at opening / standing in ring': f"{total('boardAlive')} / {total('boardStanding')}",
        'Extracted Red / Blue / Green': ' / '.join(str(events('teamsOut')[k]) for k in '012'),
        'Multiple squads extracted': sum(len(r['teamsOut']) > 1 for r in rows),
        'Entered ring': ratio(sum(len(r['entry']) for r in rows), total('players')),
        'Mean occupied / contested s': f"{total('occupied')/len(rows)/1000:.1f} / {total('contested')/len(rows)/1000:.1f}",
        'Alive at 10 s (rooms still defending)': survivors(10000),
        'Alive at 30 s (rooms still defending)': survivors(30000),
        'Alive at 60 s (rooms still defending)': survivors(60000),
        'Follower samples beyond 42': ratio(total('far'), total('samples')),
        'Rooms with rival damage': sum(r['hp'].get('rival', 0) > 0 for r in rows),
        'Rival firearm aims / all rival damage events': f"{total('pvpShots')} / {total('pvpHits')}",
        'Rival HP / Walker HP': f"{hp['rival']} / {hp['Walker']}",
        'Downs / assigned rescues / revives': f"{sum(downs.values())} / {total('assigned')} / {total('revives')}",
        'Rival downs / Walker downs': f"{downs['rival']} / {downs['Walker']}",
        'Deaths / forced wipe deaths': f"{sum(deaths.values())} / {deaths['wipe']}",
        'Rooms losing 4+ in 5 s': len(collapses),
        'First such window includes forced wipe': ratio(sum('wipe' in c for c in collapses), len(collapses)),
        'Rooms losing 8+ in 5 s': sum(r['peakLoss'] >= 8 for r in rows),
        'Rooms with two squad wipes within 5 s': pairs,
        'Apex offers / accepted': f"{total('apexOffers')} / {len(accepted)}",
        'Median accepted Apex spawn s': round(median(r['apexAt'] for r in accepted)/1000, 2) if accepted else '–',
        'Apex rooms with an attempt': sum(bool(r['attempts'].get('Apex')) for r in rows),
        **{kind+' attempts / HP / downs': f'{attempts[kind]} / {hp[kind]} / {downs[kind]}'
           for kind in ('Stalker', 'Screamer', 'Brute', 'Apex')},
        'Restraints / acid entries': f"{total('holds')} / {total('acid')}",
        'Screamer / Apex redirects': f"{redirects['Screamer']} / {redirects['Apex']}",
        'Fired rounds': total('shots'),
        'Headless ms per tick': round(total('ms') / total('ticks'), 3),
        'HP by source': dict(sorted(hp.items())),
        'Downs by source': dict(sorted(downs.items())),
        'Deaths by source': dict(sorted(deaths.items())),
    }


def direction(pairs):
    changes = [b['winners']-a['winners'] for a, b in pairs]
    return f"{sum(x>0 for x in changes)} / {changes.count(0)} / {sum(x<0 for x in changes)}"


def report(trials, label, previous=None):
    print(f'\n## {label}\n')
    print('| Measure | ' + ' | '.join(ARMS) + ' |')
    print('|---|' + '---:|'*len(ARMS))
    groups = {}
    for arm in ARMS:
        groups[arm] = s = stats([trial[arm] for trial in trials.values()])
        control = 'both' if arm in ('both10', 'both15') else 'standard'
        s['More / equal / fewer seats than control'] = direction(
            (trial[control], trial[arm]) for trial in trials.values()) if arm != control else '–'
        if previous:
            s['More / equal / fewer seats than prior build'] = direction(
                (previous[k][arm], trials[k][arm]) for k in trials)
    for key in groups['standard']:
        print('| '+key+' | '+' | '.join(str(s[key]) for s in groups.values())+' |')
    print('\nRunner controls use both specials at 0%. Other controls use standard Walkers.')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path, nargs='?')
    parser.add_argument('--case', help='restrict to one scene')
    parser.add_argument('--min-seed', type=int, default=0, help='e.g. 40 for held-out trials')
    args = parser.parse_args()
    before = read(args.before, args.case, args.min_seed)
    report(before, 'Before' if args.after else 'Finales')
    if args.after:
        after = read(args.after, args.case, args.min_seed)
        if before.keys() != after.keys() or any(
                before[k][a][f] != after[k][a][f] for k in before for a in ARMS for f in (*CONTROLS, 'sites')):
            raise ValueError('Builds must use the same roster, positions, gear and scenario inputs')
        report(after, 'After', before)
