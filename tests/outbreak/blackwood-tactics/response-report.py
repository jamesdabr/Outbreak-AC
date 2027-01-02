"""Report paired CPU squad encounters. No output is written into the game."""
import argparse
import json
from pathlib import Path
from statistics import mean, median


def load(path):
    data = {}
    for r in map(json.loads, path.read_text().splitlines()):
        key = (r['case'], r['seed'])
        if key in data or len(r['players']) != 4:
            raise ValueError(f'Duplicate or invalid squad {key}')
        if r['duration'] > 18000 or any(not p['transitions'] for p in r['players']):
            raise ValueError(f'Bad authority timeline {key}')
        data[key] = r
    if not data:
        raise ValueError(f'No encounters in {path}')
    # Matched interventions must actually have shared a common history.
    pairs = {'arrival': ('duel', 600), 'loss': ('thirty', 600),
             'break': ('thirty', 3000), 'return': ('break', 10000)}
    for (case, seed), row in data.items():
        if case not in pairs:
            continue
        control, when = pairs[case]
        if (control, seed) not in data:
            continue

        def history(r):
            return [[e for e in seq if e[0] < when]
                    for seq in [r['events'], *(p['transitions'] for p in r['players'])]]

        if history(data[control, seed]) != history(row):
            raise ValueError(f'Unmatched history in {control}/{case} with seed {seed}')
    return data


def ratio(a, b):
    return f'{100*a/b:.1f}%' if b else '–'


def measures(rows):
    people = [p for r in rows for p in r['players']]

    def total(key, group=people):
        return sum(p.get(key, 0) for p in group)

    splits = [r for r in rows if 'splitAt' in r]
    times = [r['regroupAt']-r['splitAt'] for r in splits if r['regroupAt'] is not None]
    retreat = [p for p in people if p['starts']]
    groups = [r for r in rows if r['retreatAt'] is not None]
    yield 'Squads / CPU lives', f'{len(rows)} / {len(people)}'
    yield 'Standing / deaths', f'{total("standing", rows)} / {total("deaths")}'
    yield 'Killed infected / rounds fired', f'{total("kills")} / {total("shots")}'
    yield 'Follower time over 42', ratio(total('farMs'), total('followMs'))
    yield 'Mean widest pair gap', f'{mean(r["maxGap"] for r in rows):.1f}'
    yield 'Newly isolated CPUs', total('abandoned')
    yield 'Reunited after splitting', f'{len(times)}/{len(splits)}'
    yield 'Median seconds to reunite', f'{median(times)/1000:.1f}' if times else '–'
    yield 'CPUs fleeing / fallback starts', f'{len(retreat)} / {total("starts")}'
    yield 'Fallbacks ≤1 s / restarts within 1.5 s', f'{total("flips")} / {total("restarts")}'
    yield 'Aligned movement during joint retreat', ratio(total('alignedMs', rows), total('coflightMs', rows))
    yield 'Cleared together / squads with fallback', f'{sum(r["clearedTogetherAt"] is not None for r in groups)}/{len(groups)}'
    yield 'Caught / no 3 s break by end', f'{total("caught")} / {sum("escapedAt" not in p for p in retreat)}'
    yield 'HP lost on fallback / all HP lost', f'{total("fleeDamage")} / {total("damage")}'
    yield 'CPUs killing after breaking contact', sum('reengageAt' in p for p in people)
    yield 'Seconds covering / reloading', f'{total("coverMs")/1000:.1f} / {total("reloadMs")/1000:.1f}'


def by_case(rows):
    people = [p for r in rows for p in r['players']]
    cleared = sum(r["clearedTogetherAt"] is not None for r in rows)
    far = ratio(sum(p['farMs'] for p in people), sum(p['followMs'] for p in people))
    return [len(rows), sum(r['standing'] for r in rows), sum(p['starts'] for p in people),
            sum(p.get('restarts', 0) for p in people), sum(p.get('abandoned', False) for p in people),
            far, cleared, sum(p['damage'] for p in people), sum(p['kills'] for p in people)]


def summarize(rows):
    yield from measures(rows)
    for name in ('five', 'cabin', 'return'):
        group = [r for r in rows if r['case'] == name]
        if not group:
            continue
        if name == 'five':
            early = sum(p.get('retreatAt', 1e6) <= 1000 for r in group for p in r['players'])
            yield 'Five ordinary Walkers · fallback in first second', f'{early}/{4*len(group)}'
        if name == 'cabin':
            yield 'Cabin · south exits', sum('exitedAt' in p for r in group for p in r['players'])
        if name == 'return':
            kills = sum(any(e[1] == 'zombieKill' and e[3] == -31 and e[0] >= 10000
                            for e in r['events']) for r in group)
            yield 'Fresh Walker killed after return', f'{kills}/{len(group)}'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path, nargs='?')
    args = parser.parse_args()
    runs = [load(args.before)]
    if args.after:
        a, b = runs[0], load(args.after)
        if a.keys() != b.keys() or any((r['style'], r['inputs']) != (b[k]['style'], b[k]['inputs'])
                                       for k, r in a.items()):
            raise ValueError('Different seeds, scenarios, starting actors or profiles')
        runs.append(b)
    columns = [dict(summarize(list(data.values()))) for data in runs]
    print('| Measure | Before |' + (' After |' if args.after else ''))
    print('|---|' + '---:|'*len(columns))
    for name in columns[0]:
        print('| ' + name + ' | ' + ' | '.join(str(c[name]) for c in columns) + ' |')

    print('\n| Case | Rooms | Standing | Starts | Restarts | Isolated | Far | Together | HP lost | Kills |')
    print('|---|' + '---:|'*9)
    for name in dict.fromkeys(key[0] for key in runs[0]):
        observations = [by_case([r for (case, _), r in run.items() if case == name]) for run in runs]
        cells = [' → '.join(dict.fromkeys(map(str, values))) for values in zip(*observations)]
        print('| ' + name + ' | ' + ' | '.join(cells) + ' |')


if __name__ == '__main__':
    main()
