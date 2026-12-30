"""Build the Blackwood vertical navigation fixture and run headless checks."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2]))
from web.solo.build import build_fixture
from block import STEP, bake


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--object-cache', type=Path)
    parser.add_argument('--matrix', action='store_true',
                        help='test three bridge spans in all four orientations')
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    build_fixture(HERE/'fixture.cpp', out/'vertical.cjs', (args.object_cache or out/'objects').resolve())
    layouts = [(48,0,STEP//2,out)]
    if args.matrix:
        layouts.append((48,0,0,out/'centerline'))
        for span in (36,48,60):
            for turn in range(4):
                if (span,turn) != (48,0):
                    layouts.append((span,turn,STEP//2,out/f'span-{span}-turn-{turn}'))
    for span,turn,inset,folder in layouts:
        folder.mkdir(exist_ok=True)
        print(f'Bridge span {span}, rotation {turn*90} degrees, grid inset {inset}', flush=True)
        data = bake(folder, span, turn, inset)
        (folder/'block.json').write_text(json.dumps(data))
        subprocess.run(['node', str(HERE/'check.cjs'), str(folder), str(out)], check=True)


if __name__ == '__main__':
    main()
