"""Replay the matched density study with the embedded Blackwood authority."""
import argparse
import csv
import itertools
import json
import os
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import build
from report import summarize, summarize_town


def trial(folder, key, replays=None):
    command = ['node', str(build.HERE/'encounter.cjs'), str(folder), *map(str, key)]
    if replays and key[1] == 0:
        command.append(str(replays / ('-'.join(map(str, key))+'.json')))
    p = subprocess.run(command,
                       capture_output=True, text=True, timeout=90)
    if p.returncode:
        raise RuntimeError(f'Failed {key}: {p.stderr[-1800:]}')
    row = json.loads(p.stdout)
    if (row['layout'], row['seed'], row['players'], row['walkers']) != key:
        raise ValueError(f'Unexpected scenario for {key}')
    return row


def simulate(folder, output, seeds, jobs, replays=None, layouts=build.WIDTHS, loads=build.LOADS):
    keys = list(itertools.product(layouts, range(seeds), build.PLAYERS, loads))
    # Repeat a nontrivial case in a separate process. Never pool the repeat.
    replay = (list(layouts)[1], 0, 8, 36)
    expected = trial(folder, replay)
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        rows = []
        for key, row in zip(keys, pool.map(lambda k: trial(folder, k, replays), keys), strict=True):
            if key == replay and row != expected:
                raise ValueError(f'Non-reproducible room: {expected} != {row}')
            rows.append(row)
            if len(rows) % 36 == 0:
                print(f'{len(rows)} / {len(keys)} rooms', flush=True)
    with output.open('w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=rows[0], lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--town', type=int, help='use the playable Motor Works to Rail Yard route on this map seed')
    parser.add_argument('--seeds', type=int, default=12)
    parser.add_argument('--jobs', type=int, default=min(6, os.cpu_count() or 1))
    parser.add_argument('--object-cache', type=Path, help='optional match build object directory')
    parser.add_argument('--replays', action='store_true', help='save positions twice a second for seed zero')
    args = parser.parse_args()
    if args.seeds <= 0 or args.seeds % 3 or args.jobs < 1:
        parser.error('use a positive multiple of three seeds and at least one job')
    out = args.out.resolve()
    out.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        folder = Path(tmp)
        live = args.town is not None
        layouts = build.motor_works(folder,args.town) if live else build.maps(folder)
        print('Map footprints (%)' if live else 'Solid coverage (%)', layouts, flush=True)
        build.engine(folder, (args.object_cache or out/'objects').resolve())
        replays = out/'replays' if args.replays else None
        if replays:
            replays.mkdir(exist_ok=True)
        loads = (12,36,72) if live else build.LOADS
        simulate(folder, out/'rooms.csv', args.seeds, args.jobs, replays, layouts, loads)
    results = summarize_town(out/'rooms.csv',args.town,layouts,loads) if live else summarize(out/'rooms.csv')
    (out/'RESULTS.md').write_text(results, encoding='utf8')


if __name__ == '__main__':
    main()
