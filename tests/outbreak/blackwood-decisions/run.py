"""Build a temporary native decision probe using current unedited Blackwood sources."""
from pathlib import Path
import argparse
import difflib
import subprocess
import tempfile
import sys

sys.dont_write_bytecode = True
from build_cases import build
from report import CONTROLS, summarize, summarize_encounters
from coordination import summarize_pairs

HERE = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument('repo', nargs='?', type=Path, default=HERE.parents[2])
parser.add_argument('--sanitize', action='store_true')
parser.add_argument('--out', type=Path, help='save traces, requested simulation CSVs and reports here')
parser.add_argument('--encounters', action='store_true', help='also simulate the 40 moving encounters and sensitivity checks')
parser.add_argument('--coordination', action='store_true', help='also compare two autonomous squad bots under matched rules')
parser.add_argument('--pressure', action='store_true', help='run the current policy across Walker counts, times and teammate positions')
parser.add_argument('--record', action='store_true', help='replace the requested reference reports after review')
args = parser.parse_args()
if args.pressure and not args.out:
    parser.error('--pressure requires --out for the trace files')
repo = args.repo.resolve()

def check_report(name, result):
    baseline = HERE / name
    if args.record:
        baseline.write_text(result)
        print(f'Recorded {baseline}')
    else:
        expected = baseline.read_text()
        if expected != result:
            sys.stdout.writelines(difflib.unified_diff(
                expected.splitlines(True), result.splitlines(True), name, 'observed-' + name))
            sys.exit(f'{name} changed. Inspect the differences and raw trials.')


if __name__=='__main__':
    with tempfile.TemporaryDirectory() as work:
        exe=build(Path(work), HERE/'cases.cpp', repo, args.sanitize)
        raw = subprocess.check_output([exe, *CONTROLS], text=True)
        out = args.out or Path(work)
        out.mkdir(parents=True, exist_ok=True)
        if args.pressure:
            subprocess.run([exe, '--pressure'], cwd=out, check=True)
        if args.encounters:
            subprocess.run([exe, '--encounters'], cwd=out, check=True)
            print(summarize_encounters(out/'episodes.csv'))
        if args.coordination:
            subprocess.run([exe, '--coordination'], cwd=out, check=True)
            pairs = summarize_pairs(out)
            (out/'coordination.md').write_text(pairs)
            print(pairs)
    result = summarize(raw)
    if args.out:
        (args.out / 'traces.csv').write_text(raw)
        (args.out / 'observed.md').write_text(result)
    check_report('RESULTS.md', result)
    if args.coordination:
        check_report('COORDINATION.md', pairs)
    if not args.record:
        print('PASS  (40 scenarios + 20 controls) × 4 styles × 100 seeds. All 24,000 traces match.')
        if args.coordination:
            print('PASS  Matched trial coverage, coordination controls and report.')
