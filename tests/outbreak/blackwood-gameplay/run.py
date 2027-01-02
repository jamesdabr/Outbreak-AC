"""Run focused Blackwood scenarios or complete embedded Squads rooms."""
import argparse
import csv
from concurrent.futures import ThreadPoolExecutor
from importlib import import_module
import io
import json
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path[:0] = [str(ROOT), str(HERE.parent/'blackwood-decisions')]
from build_cases import build
from tools.content import checkpoint, town
from tools.content.pack import write_routes
from web.solo.build import build_fixture

NATIVE = ('cohesion', 'rescue')
ROOM = ('downed', 'loot', 'specials', 'pacing', 'match')
# Freeze the match matrix independently of the seeds used for small encounters.
DEVELOPMENT = [(173,'open',0), (421,'dense',1), (934,'mixed',2), (92356,'mixed',3)]
VALIDATION = [(173,'dense',11), (421,'mixed',12), (934,'dense',13), (92356,'open',14),
              (173,'mixed',73), (421,'open',74), (934,'open',75), (92356,'dense',76),
              (173,'dense',77), (421,'mixed',78), (934,'mixed',79), (92356,'open',80)]


def openings():
    return [(b, d, i+81) for i, (b, d, _) in enumerate((DEVELOPMENT + VALIDATION)*2)]


def engine(out, cache, suites, directory=HERE):
    # Compile only one copy of server.cpp, even when running multiple probes.
    source = out/'scenarios.cpp'
    includes = ['#define BLACKWOOD_SCENARIO', '#include "server.cpp"']
    includes.extend(f'#include "{directory / (s + ".cpp")}"' for s in suites)
    source.write_text('\n'.join(includes)+'\n')
    build_fixture(source, out/'gameplay.cjs', cache)
    if set(suites) - {'match'}:
        site = checkpoint.Site()
        site.build()
        (out/'checkpoint.cgz').write_bytes(site.encode())
        write_routes(out/'checkpoint.routes', *site.routes())


def bake(out, base, density):
    site, _, points, graph = town.generate(base, density)
    path = out/f'{base}-{density}'
    path.with_suffix('.cgz').write_bytes(site.encode())
    write_routes(path.with_suffix('.routes'), points, graph)


def run(cmd):
    process = subprocess.run(list(map(str, cmd)), capture_output=True, text=True)
    if process.returncode:
        raise RuntimeError(f'{cmd} failed\n{process.stderr[-2400:]}')
    return process.stdout


def native(suite, out, seeds, case):
    folder = out/suite
    folder.mkdir(exist_ok=True)
    configure = import_module(suite).configure if (HERE/f'{suite}.py').exists() else None
    exe = build(folder, HERE/f'{suite}.cpp', ROOT, extra=configure)
    if suite == 'cohesion':
        for seed in seeds:
            for row in csv.DictReader(io.StringIO(run([exe, seed, 1, *case]))):
                yield {k: (v if k in ('scenario', 'style') else json.loads(v)) for k, v in row.items()}
    else:
        for seed in seeds:
            yield from map(json.loads, run([exe, seed, *case]).splitlines())


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('suite', choices=(*NATIVE, *ROOM, 'all'))
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--cache', type=Path, help='optional object cache for this revision')
    p.add_argument('--seeds', default='0,1,2', help='distinct comma-separated nonnegative integers')
    p.add_argument('--case', help='one named case within a focused suite')
    batch = p.add_mutually_exclusive_group()
    batch.add_argument('--openings', action='store_true', help='32 additional first-minute match inputs')
    batch.add_argument('--matrix', action='store_true', help='run the 16 predefined match inputs')
    p.add_argument('--town', type=int, default=173)
    p.add_argument('--density', choices=town.DENSITIES, default='mixed')
    p.add_argument('--jobs', type=int, default=1, help='independent full rooms in parallel')
    args = p.parse_args()
    out = args.out.resolve()
    out.mkdir(exist_ok=True, parents=True)
    seeds = list(map(int, args.seeds.split(',')))
    if len(seeds) != len(set(seeds)) or not all(0 <= k < 1000000 for k in seeds) or args.jobs < 1:
        p.error('use distinct seeds in [0, 999999] and positive jobs')
    if (args.matrix or args.openings) and args.suite not in ('all', 'match'):
        p.error('--matrix and --openings require match or all')
    if args.case and args.suite in ('all', 'match'):
        p.error('--case requires a focused suite')
    suites = [args.suite] if args.suite != 'all' else [*NATIVE, *ROOM]
    cache = (args.cache or out/'objects').resolve()
    # Keep the link inputs fixed across single-case and batch runs. Including
    # the staged encounters in a match build can change the opening RNG path.
    if any(s in ROOM[:-1] for s in suites):
        engine(out, cache, ROOM)
    case = [args.case] if args.case else []
    for suite in suites:
        cmd = ['node', HERE/f'{suite}.cjs', out]
        if suite in NATIVE:
            rows = list(native(suite, out, seeds, case))
        elif suite == 'match':
            room = out/'room'
            room.mkdir(exist_ok=True)
            engine(room, cache, ['match'])
            cmd = ['node', HERE/'match.cjs', room]
            keys = DEVELOPMENT + VALIDATION if args.matrix else [(args.town, args.density, k) for k in seeds]
            if args.openings:
                keys = openings()
            for base, layout in sorted({(b, d) for b, d, _ in keys}):
                bake(room, base, layout)
            jobs = [cmd + [b, d, town.ORDERS.index(town.order(b)), k] for b, d, k in keys]
            if args.openings:
                jobs = [job + ['opening'] for job in jobs]
            with ThreadPoolExecutor(max_workers=args.jobs) as pool:
                rows = list(map(json.loads, pool.map(run, jobs)))
        else:
            jobs = [cmd + [seed, *case] for seed in seeds]
            with ThreadPoolExecutor(max_workers=args.jobs) as pool:
                rows = [json.loads(line) for batch in pool.map(run, jobs) for line in batch.splitlines()]
        if not rows:
            p.error(f'{suite} returned no observations')
        name = 'openings' if suite == 'match' and args.openings else suite
        output = out/f'{name}.jsonl'
        output.write_text(''.join(json.dumps(r)+'\n' for r in rows))
        print(f'{len(rows)} rows in {output}', flush=True)


if __name__ == '__main__':
    main()
