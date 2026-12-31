"""Build the Blackwood vertical navigation fixture and run headless checks."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2]))
from web.solo.build import build_fixture
from block import STEP, bake
from tools.content import checkpoint, town
from tools.content.pack import write_routes


def highway(folder):
    """Run the ledge cases against the unmodified map and its street graph."""
    site = checkpoint.Site()
    site.build()
    points, edges = site.routes()
    (folder/'block.cgz').write_bytes(site.encode())
    write_routes(folder/'block.routes', points, edges)
    return dict(cover_cases(site), nodes=len(points))


def cover_cases(site):
    def tall_crate(x, y):
        cell = site.cells[y][x]
        return cell[1] == 5 and cell[4] == checkpoint.CRATE

    # Find each stack in the generated district instead of copying its placement list.
    stacks = [[x+3, y+3, 5] for y in range(432, 592) for x in range(432, 592)
              if tall_crate(x, y) and not tall_crate(x-1, y) and not tall_crate(x, y-1)]
    return dict(name='cover',origin=[0,0],turns=0,highway=True,stacks=stacks)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--object-cache', type=Path)
    parser.add_argument('--town', type=int, help='test playable Blackwood districts for this seed')
    parser.add_argument('--density', choices=town.DENSITIES, default='dense')
    parser.add_argument('--jobs', type=int, default=1, help='concurrent independent town fixtures')
    parser.add_argument('--matrix', action='store_true',
                        help='test three bridge spans in all four orientations')
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error('jobs must be positive')
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    build_fixture(HERE/'fixture.cpp', out/'vertical.cjs', (args.object_cache or out/'objects').resolve())
    if args.town is not None:
        site, architecture, points, graph = town.generate(args.town,args.density)
        lots = architecture.plans + [p for p in architecture.structures
                                     if not p['linked'] or p['name']=='HAYLOFT']
        lots.extend(dict(hall,aisle=True) for hall in architecture.aisles)
        for (x,y,_), approaches in zip(checkpoint.EXITS, (
                [(512,420),(458,546)], [(242,504),(320,558)], [(704,558),(704,444)]), strict=True):
            lots.append(dict(name='exit', origin=[x,y], turns=0,
                             approaches=[[a-x,b-y,0] for a,b in approaches]))
        lots.append(cover_cases(site))
        terrain = site.encode()
        def check_lot(item):
            i,plan = item
            folder = out/f"{plan['name'].lower()}-{i}"
            folder.mkdir(exist_ok=True)
            (folder/'block.cgz').write_bytes(terrain)
            write_routes(folder/'block.routes',points,graph)
            (folder/'block.json').write_text(json.dumps(dict(plan,town=True,nodes=len(points))))
            result = subprocess.run(['node', str(HERE/'check.cjs'), str(folder), str(out)],
                                    stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
            (folder/'encounters.log').write_text(result.stdout)
            if result.returncode:
                print(folder.name, result.stdout[-1500:], flush=True)
                return folder.name
            print(folder.name,'passed',flush=True)
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            failed = list(filter(None,pool.map(check_lot,enumerate(lots))))
        if failed:
            raise SystemExit('Failed town encounters: '+', '.join(failed))
        return
    layouts = [(48,0,STEP//2,out), (0,0,0,out/'highway')]
    if args.matrix:
        layouts.append((48,0,0,out/'centerline'))
        for span in (36,48,60):
            for turn in range(4):
                if (span,turn) != (48,0):
                    layouts.append((span,turn,STEP//2,out/f'span-{span}-turn-{turn}'))
    for span,turn,inset,folder in layouts:
        folder.mkdir(exist_ok=True)
        if span:
            print(f'Bridge span {span}, rotation {turn*90} degrees, grid inset {inset}', flush=True)
            data = bake(folder, span, turn, inset)
        else:
            print('Highway Approach cover', flush=True)
            data = highway(folder)
        (folder/'block.json').write_text(json.dumps(data))
        subprocess.run(['node', str(HERE/'check.cjs'), str(folder), str(out)], check=True)


if __name__ == '__main__':
    main()
