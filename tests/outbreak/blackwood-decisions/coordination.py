"""Check matched two-bot trials, then compare the same situations under each rule."""
from collections import defaultdict
from itertools import product
import csv

from report import STYLES

PURSUITS = tuple(f'P{i}' for i in range(1, 11))
RESCUES = tuple(f'R{i}' for i in range(1, 10))
COMMON = ('current', 'retreat', 'cover', 'both', 'split')
EXTRA = ('finish', 'risk', 'deadline')
INTERVENTIONS = {
    'retreat_steps': {'retreat', 'both', 'split', 'finish', 'risk'},
    'cover_changes': {'cover', 'both', 'split', 'finish', 'risk'},
    'redirects': {'split', 'finish', 'risk'},
    'holds': {'finish', 'risk'},
    'risk_steps': {'risk', 'deadline'},
}


def read_pairs(folder):
    expected = set(product(PURSUITS + RESCUES, STYLES, range(50), (1, 2), COMMON))
    expected.update(product(RESCUES[1:], STYLES, range(50), (1, 2), EXTRA))
    groups = defaultdict(dict)
    with (folder / 'coordination.csv').open(newline='') as stream:
        for r in csv.DictReader(stream):
            if None in r or not all(r.values()):
                raise ValueError(f'Malformed pair trial {r}')
            case, rule = r['id'], r['policy']
            key = (case, r['style'], int(r['seed']), int(r['front_slot']), rule)
            if key not in expected:
                raise ValueError(f'Duplicate or unexpected pair trial {key}')
            expected.remove(key)
            for field in r.keys() - {'id', 'style', 'policy', 'front_opening', 'partner_opening'}:
                r[field] = int(r[field])
            for field in ('team_up', 'bots_up', 'clear'):
                if r[field] not in (0, 1):
                    raise ValueError(f'Invalid {field} in {key}')
            for field, permitted in INTERVENTIONS.items():
                if r[field] < 0 or (r[field] and rule not in permitted):
                    raise ValueError(f'Unexpected {field} in {key}')
            if (r['team_up'] > r['bots_up'] or not 0 <= r['shots'] <= 30 or
                    any(not 0 <= r[k] <= r['shots'] for k in ('guard_shots', 'cover_shots'))):
                raise ValueError(f'Inconsistent outcome in {key}')
            time = r['revive_ms']
            if time != -1 and (time < 3000 or time >= 9000 or time % 200):
                raise ValueError(f'Invalid revive time in {key}')
            if case in PURSUITS and (time != -1 or r['team_up'] != r['bots_up']):
                raise ValueError(f'Unexpected patient in {key}')
            if case in RESCUES and r['team_up'] and time == -1:
                raise ValueError(f'Missing rescue in {key}')
            if case == 'R1' and (time != 3000 or not r['team_up'] or r['shots']):
                raise ValueError(f'Quiet rescue failed in {key}')
            groups[key[:-1]][rule] = r
    if expected:
        raise ValueError(f'Missing pair trial {min(expected)}')
    for key, arms in groups.items():
        # The first native decision runs before any experimental rule on either bot.
        first = 'front_opening' if key[3] == 1 else 'partner_opening'
        if len({r[first] for r in arms.values()}) != 1:
            raise ValueError(f'Mismatched opening conditions for {key}')
        if key[0] in ('P7', 'P8', 'R1'):
            # No wounded teammate or contested revive in these controls.
            for rule in ('retreat', 'cover', 'both'):
                if dict(arms[rule], policy='current') != arms['current']:
                    raise ValueError(f'Inactive rule changed control {key} under {rule}')
    return groups


def summarize_pairs(folder):
    groups = read_pairs(folder)
    with (folder / 'pair-scenes.csv').open(newline='') as stream:
        scenarios = list(csv.DictReader(stream))
    if [r['id'] for r in scenarios] != list(PURSUITS + RESCUES):
        raise ValueError('Missing, duplicate or unexpected pair scenario')
    cases = defaultdict(list)
    for key, arms in groups.items():
        cases[key[0]].append(arms)

    def score(row):
        return row['team_up'] and (row['id'] in RESCUES or row['clear'])

    def rate(rows, rule, measure=score):
        if rule not in rows[0]:
            return '—'
        return f'{sum(measure(r[rule]) for r in rows)/len(rows):.1%}'

    def table(headers, rows):
        output.extend(['| ' + ' | '.join(headers) + ' |',
                       '| --- |' + ' ---: |' * (len(headers)-1)])
        output.extend('| ' + ' | '.join(map(str, row)) + ' |' for row in rows)
        output.append('')

    count = sum(map(len, groups.values()))
    output = [
        '# Blackwood Solo coordination results', '',
        f'{count:,} nine-second trials across {len(groups):,} matched starting conditions. '
        'Each scenario covers four squad profiles, 50 seeds and both assignments of the two CPU slots. '
        'Each percentage in the scenario tables covers 400 trials. A dash means the rule was inapplicable.', '',
        '**Current** uses the live decision tree alone. Other columns apply additional test rules after the live decisions. '
        'See the [earlier experiment](https://github.com/jamesdabr/Outbreak-AC/blob/c0c6cce9/tests/outbreak/blackwood-decisions/COORDINATION.md) '
        'for the same scenarios before integration.', '',
        '[Experiment design and limitations](README.md#two-bot-coordination) · [Test rules](coordination.h)', '',
        '## Pursuit', '',
        'Both bots had to stay up and clear the Walkers. The final column isolates survival with the current decisions.', '',
    ]
    table(['Situation', 'Current', 'Retreat', 'Cover', 'Both', 'Split', 'Current survival'],
          ([r['id'] + ' · ' + r['situation']] + [rate(cases[r['id']], rule) for rule in COMMON] +
           [rate(cases[r['id']], 'current', lambda x: x['bots_up'])] for r in scenarios if r['id'] in PURSUITS))
    output.extend(['## Rescue', '',
                   'Both bots and the patient had to be standing at the end. Deadline changes only the decision to continue an accepted revive. '
                   'The combined rules add the same decision to Finish. R9 repeats 50 varied layouts across the four profiles and both slot assignments.', ''])
    table(['Situation', 'Current', 'Cover', 'Split', 'Finish', 'Combined', 'Deadline'],
          ([r['id'] + ' · ' + r['situation']] + [rate(cases[r['id']], rule)
            for rule in ('current', 'cover', 'split', *EXTRA)] for r in scenarios if r['id'] in RESCUES))
    output.extend(['## Rescue decisions under changing conditions', '',
                   'R9 starts with a revive in progress. An interrupted rescue can still succeed if there is time to start again. '
                   'HP lost is the mean across all 400 trials per rule, including failures.', ''])
    decisions = []
    for rule in ('current', 'cover', 'finish', 'deadline', 'risk'):
        rows = [r[rule] for r in cases['R9']]
        decisions.append([rule, sum(r['interruptions'] > 0 for r in rows),
                          sum(r['guard_shots'] > 0 for r in rows), sum(r['team_up'] for r in rows),
                          f"{sum(r['damage'] for r in rows)/len(rows):.1f}"])
    table(['Rule', 'Interrupted', 'Guard fired during aid', 'Everyone standing', 'HP lost'], decisions)
    output.extend(['## Costs and tradeoffs', '',
                   'Gains and losses count matched outcomes that flipped. HP lost and shots are averages per trial across the team. '
                   'The final column counts trials in which both bots requested the same target on at least one tick.', ''])

    def compare(ids, before, after):
        rows = [pair for case in ids for pair in cases[case]]
        gains = sum(score(r[after]) and not score(r[before]) for r in rows)
        losses = sum(score(r[before]) and not score(r[after]) for r in rows)
        def cost(k):
            return ' → '.join(f'{sum(r[p][k] for r in rows)/len(rows):.1f}' for p in (before, after))
        shared = ' → '.join(str(sum(r[p]['same_target_ticks'] > 0 for r in rows)) for p in (before, after))
        label = ids[0] if len(ids) == 1 else f'{ids[0]}–{ids[-1]}'
        return [f'{label} · {before} → {after}', len(rows), gains, losses, cost('damage'), cost('shots'), shared]

    table(['Comparison', 'Pairs', 'Gains', 'Losses', 'HP lost', 'Shots', 'Same target'],
          [compare(PURSUITS, 'current', p) for p in ('retreat', 'cover', 'both')] +
          [compare(PURSUITS, 'both', 'split'), compare(RESCUES[1:-1], 'current', 'deadline'),
           compare(RESCUES[1:-1], 'split', 'finish'), compare(RESCUES[1:-1], 'finish', 'risk'),
           compare(['R9'], 'current', 'deadline')])
    output.extend(['## Personality and slot checks', '',
                   'Each profile has 100 trials per cell. All cells use the live decisions alone. '
                   'Profile differences in these rescues include the chosen health reserves.', ''])
    table(['Squad profile', 'P2', 'R3', 'R5', 'R6', 'R8'],
          ([style] + [rate([r for r in cases[case] if r['current']['style'] == style],
                           'current') for case in ('P2', 'R3', 'R5', 'R6', 'R8')]
           for style in STYLES))
    slots = []
    for i in (1, 2):
        rows = [r for r in cases['P2'] if r['current']['front_slot'] == i]
        slots.append([f'CPU slot {i}', rate(rows, 'current', lambda x: x['bots_up']), rate(rows, 'current')])
    table(['Wounded bot in P2', 'Both standing', 'Both standing and threats cleared'], slots)
    table(['Close fast Walkers in P9', 'Both standing', 'Both standing and threats cleared'],
          ([rule, rate(cases['P9'], rule, lambda x: x['bots_up']), rate(cases['P9'], rule)] for rule in COMMON))
    return '\n'.join(output)
