"""Validate a complete, balanced extraction matrix and rebuild its summary."""
import csv
from itertools import product
from statistics import mean, median

from build import LOADS, PLAYERS, WIDTHS


def read_rooms(path, layouts=WIDTHS, loads=LOADS):
    with path.open(newline='') as file:
        rows = [{k: v if k == 'layout' else float(v) if k == 'blocked_pct' else int(v) if v else None
                 for k, v in row.items()} for row in csv.DictReader(file)]
    seeds = {r['seed'] for r in rows}
    if not seeds or seeds != set(range(len(seeds))) or len(seeds) % 3:
        raise ValueError('Expected complete lane rotations starting at seed zero')
    expected = set(product(layouts, seeds, PLAYERS, loads))
    cover = {}
    for r in rows:
        key = tuple(r[k] for k in ('layout', 'seed', 'players', 'walkers'))
        if key not in expected:
            raise ValueError(f'Duplicate or unexpected case {key}')
        expected.remove(key)
        n = r['standing_samples']
        first, apex, board = (r[k] for k in ('first_entry_ms', 'apex_ms', 'board_ms'))
        population = r['walkers'] + int(apex is not None)
        if not (0 < n and 0 <= r['swarmed_samples'] <= n and
                0 <= r['peak_chasing'] <= min(population, r['chasing_sum']) and
                r['chasing_sum'] <= r['visible_sum'] <= n*population and
                5*r['swarmed_samples'] <= r['chasing_sum'] <= n*r['peak_chasing'] and
                0 <= r['peak_gate_walkers'] <= r['walkers'] and
                0 <= r['walker_kills'] <= r['walkers'] and
                min(r['infected_hp'], r['survivor_hp'], r['infected_downs'], r['stalls']) >= 0 and
                0 <= r['escaped'] <= r['entrants'] <= r['players'] and
                r['escaped'] <= r['seats'] <= r['players'] and
                (first is None) == (r['entrants'] == 0) and
                (first is None or 0 <= first <= 120000) and
                (apex is None or first is not None and first <= apex <= 120000) and
                (board is None or first is not None and first + 60000 <= board <= 120000) and
                (board is not None or not r['escaped']) and
                cover.setdefault(r['layout'], r['blocked_pct']) == r['blocked_pct']):
            raise ValueError(f'Invalid measurements for {key}')
    if expected:
        raise ValueError(f'Missing {len(expected)} cases')
    if not all(0 < cover[a] < cover[b] < 100 for a,b in zip(layouts,list(layouts)[1:])):
        raise ValueError('Expected increasing solid coverage')
    return rows, len(seeds)


def summarize_town(path, seed, layouts, loads):
    rows, runs = read_rooms(path, layouts, loads)
    out = ['# Motor Works to Rail Yard', '',
           f'Blackwood seed {seed}. Each row covers {runs} matches per squad count '
           'with 4, 8 and 12 CPU survivors. Footprints cover the full map. '
           'Pursuers are visible infected chasing a standing survivor, averaged across samples. '
           'Stalls count two-second movement warnings, including repeats. '
           'The Apex is enabled. Ordinary refills are disabled.', '',
           '| Layout | Footprints | Walkers | First entry (median) | Apex | Escaped | Pursuers | Infected damage per starter | Stalls |',
           '| --- |' + ' ---: |'*8]
    for layout,walkers in product(layouts,loads):
        g = [r for r in rows if (r['layout'],r['walkers'])==(layout,walkers)]
        def total(column):
            return sum(r[column] for r in g)
        entry = [r['first_entry_ms'] for r in g if r['first_entry_ms'] is not None]
        cells = [layout,f"{layouts[layout]}%",walkers,
                 f'{median(entry)/1000:.1f}s' if entry else 'None',
                 f"{sum(r['apex_ms'] is not None for r in g)}/{len(g)}",
                 f"{total('escaped')}/{total('players')}",
                 f"{total('chasing_sum')/total('standing_samples'):.2f}",
                 f"{total('infected_hp')/total('players'):.1f}", total('stalls')]
        out.append('| ' + ' | '.join(map(str,cells)) + ' |')
    return '\n'.join(out)+'\n'


def summarize(path):
    rows, runs = read_rooms(path)
    coverage = {r['layout']: r['blocked_pct'] for r in rows}
    columns = ' | '.join(f'{name.title()} ({coverage[name]:g}%)' for name in WIDTHS)
    out = ['# Street density and pressure at Highway Gate', '',
           f'{len(rows)} CPU encounters across three layouts, three survivor counts and four starting crowds. '
           f'Each combination uses the same {runs} seeds. See the [setup and limits](README.md) '
           'and [individual encounters](rooms.csv).', '',
           '## How many starters escaped?', '',
           'Column headings give the share of the block occupied by solid cover. '
           'Each cell shows individual survivors who boarded as a share of all starters. '
           'The last column counts matches with at least one escape across all three layouts. '
           'Each additional four CPUs form a rival squad. The zero-Walker control still allows the Apex.', '',
           f'| CPUs | Walkers | {columns} | Matches with an escape |', '| ---: |' + ' ---: |'*5]
    for players, walkers in product(PLAYERS, LOADS):
        group = [r for r in rows if r['players'] == players and r['walkers'] == walkers]
        escaped = [sum(r['escaped'] for r in group if r['layout'] == name) for name in WIDTHS]
        cells = [f'{100*x/(players*runs):.1f}% ({x}/{players*runs})' for x in escaped]
        cells.append(f"{sum(r['escaped'] > 0 for r in group)}/{len(group)}")
        out.append(f'| {players} | {walkers} | ' + ' | '.join(cells) + ' |')
    out.extend(['', '## Pressure and access', '',
                f'Each row covers {runs} encounters. The first four results count rooms where someone entered '
                'the defense area, the Apex spawned, boarding opened or someone escaped. '
                'Crowd and Chasing are medians of per-match peaks. Crowd counts common infected within '
                '32 units of the gate. Chasing counts visible infected within 25 units focused on one standing CPU.', '',
                f"Across {sum(r['standing_samples'] for r in rows):,} samples, we measured how often each "
                'standing CPU faced five or more visible pursuers. The 5+ column averages these percentages '
                'with equal weight per match. Damage is per starter and includes hits after a down.', '',
                '| Layout | CPUs | Walkers | Entered | Apex | Opened | Escaped | Crowd | Chasing | 5+ | HP lost to infected | HP lost to survivors |',
                '| --- |' + ' ---: |'*11])
    for name, players, walkers in product(WIDTHS, PLAYERS, LOADS):
        g = [r for r in rows if (r['layout'], r['players'], r['walkers']) == (name, players, walkers)]
        rooms = [sum(r['entrants'] > 0 for r in g), sum(r['apex_ms'] is not None for r in g),
                 sum(r['board_ms'] is not None for r in g), sum(r['escaped'] > 0 for r in g)]
        peaks = [median(r[k] for r in g) for k in ('peak_gate_walkers','peak_chasing')]
        swarmed = mean(100*r['swarmed_samples']/r['standing_samples'] for r in g)
        hp = [f'{mean(r[k] for r in g)/players:.1f}' for k in ('infected_hp','survivor_hp')]
        cells = [name, players, walkers, *rooms, *peaks, f'{swarmed:.1f}%', *hp]
        out.append('| ' + ' | '.join(map(str, cells)) + ' |')
    return '\n'.join(out)+'\n'


if __name__ == '__main__':
    from pathlib import Path
    import sys
    print(summarize(Path(sys.argv[1])), end='')
