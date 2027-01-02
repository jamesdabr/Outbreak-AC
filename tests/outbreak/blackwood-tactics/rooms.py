"""Reuse the complete-room builds for fresh seeds or alternating serial replays."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/'blackwood-gameplay'))
import run as lab


def play(folder, base, density, seed):
    order = lab.town.ORDERS.index(lab.town.order(base))
    return json.loads(lab.run(['node', lab.HERE/'match.cjs', folder/'room', base, density, order, seed]))


def save(folder, name, rows):
    (folder/f'{name}.jsonl').write_text(''.join(json.dumps(row)+'\n' for row in rows))


def replay(before, after):
    # Compare only one room at a time. Repeatability is about the match
    # itself. Wall time and the time of ticks offering sites will vary.
    folders = [before, after]
    records = {p: {r['seed']: r for r in map(json.loads, (p/'match.jsonl').read_text().splitlines())}
               for p in folders}
    for name in {f'{b}-{d}' for b, d, _ in lab.DEVELOPMENT + lab.VALIDATION}:
        for suffix in ('.cgz', '.routes'):
            files = [p/'room'/(name+suffix) for p in folders]
            if files[0].read_bytes() != files[1].read_bytes():
                raise ValueError(f'{name}{suffix} differs between builds')
    results = {p: [] for p in folders}
    for seed in (75, 78, 0, 11):
        for p in folders:
            ref = records[p][seed]
            row = play(p, ref['town'], ref['density'], seed)
            changed = [key for key in row.keys() | ref.keys()
                       if key not in ('ticks', 'spawn') and row.get(key) != ref.get(key)]
            if changed:
                raise ValueError(f'{p} {seed} did not reproduce {changed}')
            results[p].append(row)
            print(p, seed, row['ticks'], flush=True)
        folders.reverse()
    for p in folders:
        save(p, 'serial', results[p])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('--replay-with', type=Path, help='compare two existing game builds serially')
    parser.add_argument('--jobs', type=int, default=1)
    args = parser.parse_args()
    if args.replay_with:
        replay(args.folder, args.replay_with)
    else:
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            jobs = [(args.folder, b, d, 90+i) for i, (b, d, _) in enumerate(lab.VALIDATION)]
            save(args.folder, 'reserve', pool.map(lambda job: play(*job), jobs))
