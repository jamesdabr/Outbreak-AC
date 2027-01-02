"""Build the pursuit fixture against the selected checkout and bake the live town."""
import argparse
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('out', type=Path)
parser.add_argument('--root', type=Path, default=HERE.parents[2], help='source checkout for comparison')
parser.add_argument('--cache', type=Path)
parser.add_argument('--baseline', action='store_true', help='collect failures without enforcing the fix')
args = parser.parse_args()
sys.path.insert(0, str(args.root.resolve()))
from web.solo.build import build_fixture
from tools.content import town
from tools.content.pack import write_routes

out = args.out.resolve()
out.mkdir(parents=True, exist_ok=True)
for name, seed in [('town', 173), ('clinic', 421)]:
    site, _, points, graph = town.generate(seed, 'dense')
    (out/f'{name}.cgz').write_bytes(site.encode())
    write_routes(out/f'{name}.routes', points, graph)
build_fixture(HERE/'fixture.cpp', out/'pursuit.cjs', (args.cache or out/'objects').resolve())
subprocess.run(['node', HERE/'check.cjs', out, 'baseline' if args.baseline else 'check'], check=True)
