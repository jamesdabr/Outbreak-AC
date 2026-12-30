"""Verify the pressure matrix and summarize recorded Blackwood rooms. Standard library only."""
import argparse
import csv
import json
import sys
from collections import Counter, defaultdict
from itertools import product
from math import dist
from pathlib import Path
from statistics import mean


MODES = ('Squads', 'Rogues')
PROFILES = ('Aggressive', 'Cautious', 'Opportunistic', 'Objective')
LOADS = (0, 1, 2, 3, 5, 10, 15, 25, 50, 100)
CLOCKS = (840, 660, 540, 420, 300, 180, 60, 30)
EXITS = {(512, 456): 'Highway Gate', (320, 504): 'Helipad', (704, 504): 'Rail Yard'}
sys.path.insert(0, str(Path(__file__).resolve().parents[3]))
from tools.content.checkpoint import HUBS, TERMINALS, EXITS as EXIT_POINTS
LANDMARKS = [p[:2] for p in (*HUBS, *TERMINALS, *EXIT_POINTS)]


def rows(filename):
    with filename.open(newline='') as f:
        for row in csv.DictReader(f):
            if None in row or None in row.values():
                raise ValueError(f'Incomplete or malformed row in {filename}')
            yield {k: int(v) if v.lstrip('-').isdigit() else v for k, v in row.items()}


def write_csv(path, records):
    with path.open('w', newline='') as f:
        w = csv.DictWriter(f, fieldnames=records[0], lineterminator='\n')
        w.writeheader()
        w.writerows(records)


def table(head, data):
    print('| ' + ' | '.join(head) + ' |')
    print('| --- ' + '| ---: ' * (len(head)-1) + '|')
    for row in data:
        print('| ' + ' | '.join(map(str, row)) + ' |')
    print()


def rate(count, n):
    return f'{100*count/n:.1f}%'


def snapshots(folder):
    # Check every core combination exactly once. Controls have distinct keys
    # even if their observations are identical to a row in the main matrix.
    missing = set(product(MODES, PROFILES, CLOCKS, LOADS,
                          ('alone', 'near', 'far', 'wounded', 'down'),
                          ('front', 'back', 'surround', 'blocking'),
                          ('idle', 'chase', 'wounded', 'wave'), ('open', 'doorway')))
    seen, totals = set(), Counter()
    approach, spacing, aid, shots = defaultdict(Counter), defaultdict(Counter), Counter(), Counter()
    for r in rows(folder/'states.csv'):
        test = r['test']
        totals[test] += 1
        assert 0 <= r['chasing'] <= r['nearby'] <= r['walkers']
        key = tuple(r[k] for k in ('mode', 'profile', 'left', 'walkers', 'support', 'side', 'pack', 'layout'))
        if test == 'core':
            missing.remove(key)
            if r['support'] == 'down' and r['side'] == 'front' and r['pack'] == 'chase' and r['layout'] == 'open':
                aid[r['walkers']] += r['aid'] >= 0
            continue
        key += (test, r['exit_gap'], r['mates'], r['mate_gap'], r['hp'], r['gun'], r['mag'], r['opponent'])
        assert key not in seen
        seen.add(key)
        if test == 'zone' and r['exit_gap'] in (25, 100):
            approach[r['walkers'], r['exit_gap'], r['left']][r['action']] += 1
        if test == 'spacing' and not r['walkers'] and r['mates'] == 1:
            spacing[r['mate_gap'], r['left']][r['action']] += 1
        if test == 'loadout' and r['shot'] == 'rival':
            shots[r['opponent']] += 1
    assert not missing
    assert totals == dict(core=102400, spacing=6400, zone=1600, loadout=11520, **{'return': 320})
    print('## One decision at a time\n')
    print('122,240 observations include 102,400 fully crossed cases and 19,840 controls. '
          'The table counts horde retreats by eight healthy, lone rifle users across both modes and four profiles. '
          'Each starts in an open lane with the closest pursuer 16 units ahead when present. '
          'The final column uses separate cases with a downed ally five units away, 84 units from the exit, across all eight clocks.\n')
    table(['Walkers placed', '05:00 at 100', '05:00 at 25', '01:00 at 100', '00:30 at 100', 'Aid attempts / 64'],
          ([n, *(approach[n, gap, left]['escape horde'] for gap, left in
                 [(100, 300), (25, 300), (100, 60), (100, 30)]), aid[n]] for n in LOADS))
    print('With a clear lane and one standing partner, the following counts show how often the CPU chose '
          '“wait for squad” out of eight decisions per cell. Distances are in map units.\n')
    table(['Partner distance', '14:00', '11:00', '09:00', '07:00', '05:00', '03:00', '01:00', '00:30'],
          ([gap, *(spacing[gap, t]['wait for squad'] for t in CLOCKS)] for gap in (5, 25, 50, 100, 250)))
    print(f"In 3,840 matched loadout cases per condition, bots fired at the rival {shots['neutral']:,} times "
          f"without a prior incident and {shots['hostile']:,} times after a recent hostile hit. "
          "These counts include empty guns and cases where the CPU had to prioritize Walkers.\n")


def encounters(folder):
    missing = set(product(MODES, PROFILES, (300, 60, 30), LOADS, ('alone', 'near', 'far', 'down'),
                          ('front', 'back', 'surround'), ('chase', 'wave'), (51, 52)))
    data = list(rows(folder/'progress.csv'))
    for r in data:
        missing.remove(tuple(r[k] for k in ('mode', 'profile', 'left', 'walkers', 'support', 'side', 'pack', 'seed')))
        assert 0 <= r['retreat_ms'] <= r['active_ms'] <= min(90, r['left'])*1000
        assert r['attempts'] >= r['hits'] >= 0
        assert not r['boarded'] or (r['ring_ms'] >= 0 and r['open_ms'] >= 0)
        assert r['walkers'] or (not r['damage'] and not r['attempts'])
    assert not missing

    def summary(k, group):
        return (k, len(group), rate(sum(0 <= r['ring_ms'] <= 15000 for r in group), len(group)),
                rate(sum(r['ring_ms'] >= 0 for r in group), len(group)),
                rate(sum(r['boarded'] for r in group), len(group)),
                f"{mean(r['retreat_ms'] for r in group)/1000:.1f}",
                sum(r['outside_grid'] for r in group))

    print('## Moving encounters\n')
    print('11,520 flat-floor trials begin 84 units from the exit. Each Walker count has the same mix of '
          'profiles, modes, partners, approach directions, seeds and defense conditions. Times are per focal CPU. '
          'A retreat second is one second spent in “escape horde”. A grid flag means either survivor left the modeled graph.\n')
    print('**Use the 15-second column to compare approaches.** Even a partner starting 50 units away '
          'can cover at most 240 more units in that window, inside the 300-unit graph. Full trials last '
          'up to 90 seconds. Their later results include out-of-grid movement and are sensitive to graph size.\n')
    columns = ['Trials', 'Ring by 15s', 'Ever in ring', 'Boarded', 'Mean retreat (s)', 'Grid flags']
    table(['Walkers placed', *columns], (summary(n, [r for r in data if r['walkers'] == n]) for n in LOADS))
    print('The next comparison fixes the start at 05:00 with five or more Walkers and a fresh 60-second hold. '
          'A near partner starts five units to the side. A far partner starts 50 units away.\n')
    crowded = [r for r in data if r['walkers'] >= 5 and r['left'] == 300]
    table(['Partner', *columns], (summary(k, [r for r in crowded if r['support'] == k])
                                  for k in ('alone', 'near', 'far', 'down')))
    print('The same 2,304 trials grouped by pack direction show how a retreat can take a CPU '
          'straight toward the exit when the pack is behind it.\n')
    table(['Walker approach', *columns], (summary(k, [r for r in crowded if r['side'] == k])
                                          for k in ('back', 'front', 'surround')))
    print('Starting clock and defense credit vary together. Each row includes all Walker counts and support states.\n')
    table(['Start and defense left', *columns], (summary(label, [r for r in data if r['left'] == t])
          for t, label in [(300, '05:00 · 60s'), (60, '01:00 · 20s'), (30, '00:30 · open')]))
    print(f"The focal bot took {sum(r['hits'] for r in data):,} hits from "
          f"{sum(r['attempts'] for r in data):,} windups. Open ground, instantaneous turns and no body blocking "
          "make dodging unusually easy here. Use the room traces for damage and survival.")


def room(d, actors):
    mode, seed, site = d['mode'], d['seed'], EXITS[tuple(d['exit'])]
    frames = [m for m in d['moments'] if m[0] >= 600000]
    assert frames[0][0] == 600000 and frames[-1][0] == 900000
    assert len(frames[0][3]) == (14 if mode == 'squads' else 30)
    events = [e for e in d['events'] if e[0] >= 600000]
    entrants = {e[2] for e in events if e[1] == 'presence' and e[4]}
    early = {e[2] for e in events if e[1] == 'presence' and e[4] and e[0] <= 660000}
    escaped = {e[2] for e in events if e[1] == 'extract'}
    assert escaped <= entrants and len(escaped) == d['winners'] <= d['seats']
    boards = [e[0] for e in events if e[1] == 'board']
    assert len(boards) == int(frames[-1][2])
    credit = 60000 - min([m[1] for m in frames] + [e[5] for e in events if e[1] == 'presence'])
    eligible = {p[0] for p in frames[0][3] if p[2] in (0, 1, 4)}
    assert entrants <= eligible
    approach, stalled = set(entrants), 0
    decisions = defaultdict(list)
    for decision in d['decisions']:
        if decision[0] >= 600000:
            decisions[decision[1]].append(decision)
    for idx, bot in enumerate(frames[-1][3]):
        who = bot[0]
        if who not in eligible:
            continue
        active = [(t, ps[idx]) for t, _, _, ps in frames if ps[idx][2] == 0]
        gaps = [dist(p[5:7], d['exit']) for _, p in active]
        if gaps and min(gaps) <= 80:
            approach.add(who)
        tail = [p for t, p in active if t >= 840000]
        orders = [a for a in decisions[who] if a[0] >= 840000]
        # Require 61 consecutive standing samples, sustained movement input
        # and regularly refreshed boarding orders. Never fill an early end.
        stuck = (len(tail) == 61 and all(p[7] for p in tail) and
                 max(dist(p[5:7], bot[5:7]) for p in tail) <= .25 and
                 len(orders) >= 40 and all(a[2] == 'board' for a in orders))
        stalled += stuck
        actors.append(dict(mode=mode, seed=seed, site=site, bot=who, entered=int(who in entrants),
                           escaped=int(who in escaped), closest_xy=round(min(gaps), 2) if gaps else '',
                           final_life=bot[2], last_xy=round(dist(bot[5:7], d['exit']), 2),
                           board_stall=int(stuck), orders_last_min=len(orders),
                           max_offset_last_min=round(max(dist(p[5:7], bot[5:7]) for p in tail), 3)
                           if len(tail) == 61 else ''))
    downs = [e for e in events if e[1] == 'down']
    return dict(mode=mode, seed=seed, site=site, eligible=len(eligible), approach=len(approach),
                entered=len(entrants), entered_first_minute=len(early),
                best_hold_s=credit/1000, end_hold_s=(60000-frames[-1][1])/1000,
                open_ms=boards[0] if boards else '', escaped=len(escaped), seats=d['seats'], stalls=stalled,
                downs=len(downs), infected_downs=sum(e[2] < 0 for e in downs),
                wave_samples=sum(w[4] > 0 for w in d['waves']), peak_common=max(w[1] for w in d['waves']))


def sample_orders(d, groups, progress):
    # Decision events fire on changes and roughly once a second. Counting
    # events directly would give rapidly changing actions more weight.
    timeline = iter(d['decisions'])
    order, latest = next(timeline, None), {}
    for idx, (t, _, opened, players) in enumerate(d['moments'][:-1]):
        if t == 900000:
            continue
        while order and order[0] <= t:
            latest[order[1]] = order
            order = next(timeline, None)
        for slot, p in enumerate(players):
            cmd = latest.get(p[0])
            if p[2] or not cmd or t - cmd[0] > 1250:
                continue
            if t < 300000:
                stage = 'Gather'
            elif t < 600000:
                stage = 'Make the run'
            elif opened:
                stage = 'Boarding open'
            elif dist(p[5:7], d['exit']) <= 32:
                stage = 'Defending · inside'
            else:
                stage = 'Defending · outside'
                count = cmd[3]
                band = '0' if not count else '1–2' if count < 3 else '3–5' if count < 6 else '6+'
                groups[band][cmd[2]] += 1
                nxt, _, _, others = d['moments'][idx+1]
                after = others[slot]
                assert after[0] == p[0]
                if nxt == t+1000 and nxt < 900000 and after[2] == 0:
                    delta = dist(p[5:7], d['exit']) - dist(after[5:7], d['exit'])
                    progress[cmd[2]]['closer' if delta > 1 else 'farther' if delta < -1 else 'flat'] += 1
                    progress[cmd[2]]['delta'] += delta
            groups[stage][cmd[2]] += 1


def order_summary(groups, progress):
    def breakdown(label):
        counts = groups[label]
        total = sum(counts.values())
        return [label, f'{total:,}', *(rate(counts[a], total) if total else '—'
                                       for a in ('escape horde', 'regroup', 'approach exit', 'board'))]

    print('\n## What the CPUs were doing\n')
    print('One observation per standing CPU per second, using its last order up to 1.25 seconds old. '
          'This avoids overcounting bots that change their minds frequently. Each observation has equal '
          'weight, so larger rooms and longer-lived bots contribute more. Only selected actions are shown.\n')
    columns = ['Samples', 'Flee horde', 'Regroup', 'Approach exit', 'Board']
    table(['Phase', *columns], (breakdown(label) for label in
          ('Gather', 'Make the run', 'Defending · outside', 'Defending · inside', 'Boarding open')))
    print('Outside the defense ring before boarding, the latest order reports the following numbers '
          'of visible infected within 25 units. These include special infected. A retreat order can '
          'persist after a CPU has escaped the immediate threat.\n')
    table(['Nearby infected', *columns], (breakdown(label) for label in ('0', '1–2', '3–5', '6+')))
    print('For bots outside before boarding, compare distance to the exit one second later. '
          'Both samples must show the same CPU standing. The middle band allows a one-unit change. '
          'A bot may change orders or take a useful detour during the interval.\n')
    # Include all orders, even the ones omitted from the breakdown. Net
    # distance guards against renaming a retreat without improving movement.
    total = Counter()
    for counts in progress.values():
        total.update(counts)
    movement = []
    for label in ('All orders', 'escape horde', 'regroup', 'approach exit', 'engage', 'flank', 'avoid'):
        c = total if label == 'All orders' else progress[label]
        n = c['closer'] + c['flat'] + c['farther']
        if n:
            movement.append([label, f'{n:,}', *(rate(c[k], n) for k in ('closer', 'flat', 'farther')),
                             f"{c['delta']/n:+.2f}"])
    table(['Starting order', 'Seconds', 'Closer', 'Within ±1', 'Farther', 'Mean gain (units)'], movement)


def pvp(d):
    # Count each pair once per phase and room, even across redeployments.
    # Return fire within four seconds of damage is a separate, stricter signal.
    positions = {t: {p[0]: p[5:7] for p in players} for t, _, _, players in d['moments']}
    for start, phase in enumerate(('Gather', 'Make the Run', 'Extraction')):
        shots = [e for e in d['events'] if e[1] == 'cpuAim' and e[0] // 300000 == start]
        directed = {(a, b) for _, _, a, b, _, _ in shots}
        assert all(a != b and min(a, b) >= 2 for a, b in directed)
        pairs = set()
        nearby = 0
        for t, _, a, b, _, _ in shots:
            pair = tuple(sorted((a, b)))
            if pair in pairs:
                continue
            pairs.add(pair)
            # Use the preceding sample in case boarding ends the match early.
            pos = positions[max(1000, t//1000*1000)]
            nearby += any(dist(pos[a], p) <= 40 and dist(pos[b], p) <= 40 for p in LANDMARKS)
        yield dict(mode=d['mode'], seed=d['seed'], phase=phase, pairs=len(pairs), nearby=nearby,
                   exchanged=len(directed)-len(pairs), attempts=len(shots),
                   returns=sum(e[5] for e in shots))


def pvp_summary(records):
    totals = defaultdict(Counter)
    for r in records:
        totals[r['mode'], r['phase']].update({k: r[k] for k in ('pairs', 'nearby', 'exchanged', 'attempts', 'returns')})
    print('\n## CPU firefights\n')
    print('A pair counts once per match and phase when one CPU aims a firearm at the other. '
          'Near a site counts pairs within 40 units of the same hub, terminal or exit at the one-second sample '
          'preceding their first attempt. This measures location even when a site is inactive. '
          'Both ways means each aimed at the other at least once that phase. Return fire counts attempts '
          'against the most recent attacker within four seconds of taking damage. Attempts are recorded '
          'before accuracy and obstruction checks. Each row combines six rooms.\n')
    table(['Mode and phase', 'Pairs', 'Near a site', 'Both ways', 'Attempts', 'Return fire'],
          ([f"{mode.title()} · {phase}", r['pairs'], r['nearby'], r['exchanged'], r['attempts'], r['returns']]
           for (mode, phase), r in totals.items()))


def rooms(folder, logs):
    results, actors, firefights = [], [], []
    groups, progress = defaultdict(Counter), defaultdict(Counter)
    for name in MODES:
        for seed in range(11, 17):
            d = json.loads((logs/f'{name.lower()}-{seed}.json').read_text())
            assert (d['mode'], d['seed']) == (name.lower(), seed)
            results.append(room(d, actors))
            firefights.extend(pvp(d))
            sample_orders(d, groups, progress)
    write_csv(folder/'pvp.csv', firefights)
    write_csv(folder/'rooms.csv', results)
    write_csv(folder/'bots.csv', actors)
    print(f"Across 12 matches, {sum(r['approach'] for r in results)} of {len(actors)} eligible bots "
          f"came within 80 units, {sum(r['entered'] for r in results)} entered the ring and "
          f"{sum(r['escaped'] for r in results)} escaped. Boarding opened in "
          f"{sum(bool(r['open_ms']) for r in results)} matches.\n")
    for r in results:
        if r['stalls']:
            stalled = [p for p in actors if p['mode'] == r['mode'] and p['seed'] == r['seed'] and p['board_stall']]
            gaps = [p['last_xy'] for p in stalled]
            print(f"**{r['mode'].title()} {r['seed']} at {r['site']}** had {r['stalls']} bots still trying "
                  f"to board with {r['seats']-r['escaped']} seats unused. Their final distances ranged from "
                  f"{min(gaps):.2f} to {max(gaps):.2f} units. The largest deviation from any of their final "
                  f"positions over the last minute was {max(p['max_offset_last_min'] for p in stalled):.2f} units.\n")
    print('## Blackwood rooms\n')
    print('Each row is a full headless match. Both human slots disconnect after the first tick. '
          'Squads has 14 CPUs with two missing from the first squad. Rogues has 30 CPUs. '
          'Each seed starts with empty rotation history. Small samples and different rosters limit comparisons.\n')
    table(['Room', 'Site', 'Live at 05:00', 'Within 80', 'Inside by 04:00', 'Inside 32 ever', 'Best hold (s)', 'End hold (s)',
           'Escaped / seats', 'Stalled'],
          ([f"{r['mode'].title()} {r['seed']}", r['site'], r['eligible'], r['approach'], r['entered_first_minute'], r['entered'],
            r['best_hold_s'], r['end_hold_s'], f"{r['escaped']} / {r['seats']}", r['stalls']] for r in results))
    for name in MODES:
        group = [r for r in results if r['mode'] == name.lower()]
        values = Counter()
        for r in group:
            values.update({k: v for k, v in r.items() if isinstance(v, int)})
        print(f"- {name} reached the ring with {values['entered']} of {values['eligible']} eligible bots. "
              f"Boarding opened in {sum(bool(r['open_ms']) for r in group)} of six rooms. "
              f"{values['escaped']} escaped. Infected caused {values['infected_downs']} of {values['downs']} "
              "down events in the last phase.")
    print('\nLive includes downed survivors at the cutoff. Approach counts any standing one-second sample '
          'within 80 units or a confirmed entry. Ring entries count distinct CPUs in the engine’s presence events '
          'during the first minute of defense and across the whole extraction phase. '
          'Best hold uses those events and one-second snapshots. An empty ring pauses credit and starts losing it '
          'after ten seconds. Boarding requires a 60-second hold, then a four-unit horizontal radius and two-unit height tolerance.\n')
    print('A stall requires standing with movement input at all 61 samples of the final minute, '
          'never more than 0.25 map units from the last position, and at least 40 CPU reports, all “board”. '
          'This identifies a symptom. Position samples cannot distinguish navigation, body collision and terrain.\n')
    print(f"All-round Director samples with at least one accepted horde or overrun order appeared in "
          f"{sum(r['wave_samples'] > 0 for r in results)} of 12 rooms. These include redirects. "
          "An order does not establish that a horde reached a particular player.")
    pvp_summary(firefights)
    order_summary(groups, progress)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    p.add_argument('rounds', type=Path)
    args = p.parse_args()
    print('# Blackwood CPU pressure results\n')
    print('See [method and reproduction](README.md#pressure-study) for the setup and limitations. '
          'Only the full rooms use Blackwood physics, the live Director and the full roster of CPU opponents.\n')
    rooms(args.output, args.rounds)
    print()
    snapshots(args.output)
    encounters(args.output)


if __name__ == '__main__':
    main()
