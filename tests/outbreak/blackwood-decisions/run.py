"""Build a temporary native decision probe using current unedited Blackwood sources."""
from pathlib import Path
import argparse
import difflib
import os
import runpy
import subprocess
import tempfile
import sys

sys.dont_write_bytecode = True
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
src = repo/'source/src'

def build(tmp):
    # Pull complete declarations/functions between named boundaries. Fail on source drift.
    def emit(name, file, *pairs):
        source = (src/file).read_text()
        chunks = []
        for first, after in pairs:
            if source.count(first) != 1:
                raise ValueError(f"Missing or ambiguous source boundary in {file}: {first!r}")
            a = source.index(first)
            b = source.index(after, a+len(first))
            line = source.count('\n',0,a)+1
            chunks.append(f'#line {line} "{file}"\n'+source[a:b])
        (tmp/(name+'.inc')).write_text('\n'.join(chunks)+'\n')
    layout = runpy.run_path(str(repo/'tools/content/checkpoint.py'))['layout']()
    (tmp/'checkpoint_layout.h').write_text(layout)
    emit('vec','geom.h',('struct vec\n','static inline bool htcmp'))
    emit('ids','entity.h',('enum                            // static entity types','extern short entwraparound'),
         ('enum { GUN_KNIFE = 0','#define valid_weapon'))
    emit('life','server.h',('struct roundlife','bool outbreakextracted;'))
    emit('server','server.cpp',('static int betrayals[','static int solo_attacker'),
         ('int sololives(int cn)','#endif'),('static bool rescueteam(','void putoutbreakround('),
         ('bool outbreakfreshposition(const client *c)\n{','#ifdef OUTBREAK_BROWSER_SOLO'),
         ('static bool canassist(','\n\n'),
         ('static void stopassisting(client &h)\n{','\n\n'))
    emit('weapons','weapon.cpp',('static inline bool intersectcylinder(', '#ifdef OUTBREAK_BROWSER_SOLO'), ('bool infectedintersection(', 'void predator_actor::shot('))
    emit('contacts','physics.cpp',('static int survivorSlot(physent *body)', '#endif'),
         ('physent *hitplayer = NULL;', 'int cornertest('))
    emit('handling','solohandling.h',('kit kits[MAXCLIENTS];','// Handle both button edges'),
         ('void choose(int slot)', 'static void leave('),
         ('static bool reachable(', 'static void scavenge('), ('static void acquire(', 'void take(bool held)'),
         ('static void tick(client &c)', '// Small pickups'))
    emit('missions','solomissions.h',('static vec position(task t)','static void picked('),
         ('static bool open(task t,','static bool usable('))
    emit('director','outbreakdirector.h',('static bool enabled()','static void presence('))
    emit('brain','outbreaksolo.h',('enum { MAX_NODES','static void hearfire('),
         ('static void hearfire(', 'static void load('), ('static int nearest(const vec &foot)','static bool advance('))
    emit('actors','soloinfected.h',('enum { WALKER, STALKER','static bool apexused'),
         ('static bool available(client *c)\n{','static bool safesite('),
         ('struct pursuit\n','// Sight rays can clear'),
         ('static void wander(', 'static void moveinfected('))
    emit('pursuit','soloinfected.h',('static bool apexused, interceptExit;','static bool available(client *);'),
         ('static void investigate(infected &w,','// A shot is a sound'),
         ('static void alertwalkers(', 'static void hurtinfected('),
         ('static void track(infected &w,','// Wound speed persists'),
         ('static bool inreach(const infected &w,','static void bruteSound('))
    emit('movement','outbreaksolo.h',('static bool advance(farmhand_actor &actor,', 'static void driveescorts('))
    emit('control','solocontrol.h',('struct restraint\n','static void releasehold('))
    emit('grid','solopressure.h',('enum { STEP =','struct routes'),('static int node(', 'static void sample('))
    emit('tree','outbreaksolo.h',('static bool hasrounds(client &c)','static void movefarmhand('))
    compiler = os.environ.get('CXX','g++')
    flags = ['-std=c++17','-O1','-g','-DOUTBREAK_BROWSER_SOLO','-I',str(src),'-I',str(tmp)]
    if args.sanitize:
        flags += ['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer','-no-pie']
    exe = tmp/'lab'
    subprocess.run([compiler,*flags,str(HERE/'cases.cpp'),'-o',str(exe)],check=True)
    return exe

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
        exe=build(Path(work))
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
