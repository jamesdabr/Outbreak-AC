"""Compile each combat probe in isolation, then run independent seeded rooms."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import shutil
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/'blackwood-gameplay'))
from run import engine, run

SUITES = ('engage', 'pvp', 'track', 'opening', 'finale')
TACTICS = ('response', 'aid', 'deadline')


def prepare(folder, suite):
    # The fixture includes server.cpp from its own output directory. Patch
    # only its private copy of the gait predicate. The same executable runs
    # both control and treatments. The deployed game has no runtime switch.
    if suite not in ('engage', 'opening', 'finale', *TACTICS):
        return
    src = HERE.parents[2]/'source/src'
    for name in ('server.cpp', 'outbreaksolo.h'):
        shutil.copyfile(src/name, folder/name)
    code = (src/'soloinfected.h').read_text()
    entry = 'static pursuit gait(const infected &w)'
    gate = 'w.hp < WALKER_HP || w.alarm.running(sg->gamemillis)'
    if code.count(entry) != 1 or code.count(gate) != 1:
        raise RuntimeError('Walker gait changed. Review the running experiment.')
    code = code.replace(entry, f'#include "{HERE / "running.h"}"\n'+entry)
    (folder/'soloinfected.h').write_text(code.replace(gate, 'trialRunning(w) || '+gate))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('suite', choices=(*SUITES, *TACTICS, 'all'))
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--cache', type=Path)
    parser.add_argument('--jobs', type=int, default=1)
    parser.add_argument('--case')
    parser.add_argument('--seeds', default='0,1,2,3')
    args = parser.parse_args()
    seeds = list(map(int, args.seeds.split(',')))
    if args.jobs < 1 or len(seeds) != len(set(seeds)) or not all(0 <= k < 1000000 for k in seeds):
        parser.error('use distinct seeds in [0, 999999] and positive jobs')
    if args.case and args.suite == 'all':
        parser.error('choose a suite before selecting a case')
    out = args.out.resolve()
    for suite in SUITES if args.suite == 'all' else [args.suite]:
        probes = HERE.parent/'blackwood-tactics' if suite in TACTICS else HERE
        folder = out/suite
        folder.mkdir(parents=True, exist_ok=True)
        prepare(folder, suite)
        engine(folder, (args.cache or out/'objects').resolve(), [suite], probes)
        jobs = [['node', probes/f'{suite}.cjs', folder, seed, *([args.case] if args.case else [])]
                for seed in seeds]
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            rows = [json.loads(line) for batch in pool.map(run, jobs) for line in batch.splitlines()]
        if not rows:
            parser.error(f'{suite} returned no observations')
        dest = out/f'{suite}.jsonl'
        dest.write_text(''.join(json.dumps(r, separators=(',', ':'))+'\n' for r in rows))
        print(f'{len(rows)} rows in {dest}', flush=True)


if __name__ == '__main__':
    main()
