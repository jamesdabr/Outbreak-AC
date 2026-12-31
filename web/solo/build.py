"""Compile the solo profile of the existing browser client into a local cache."""
from .solo_version import revision
import hashlib
from tools.content import checkpoint, farmhand, town
from tools.content.pack import assets, inputs as pack_inputs
import concurrent.futures
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HERE = ROOT / 'apps/player'
CFG = json.loads((ROOT / 'web/build/client-config.json').read_text())
PORTS = [s.replace('["png"]', '["png","jpg"]') for s in CFG['ports']]
SRC = ROOT / 'source/src'


def sources():
    objects = (SRC / 'Makefile').read_text().split('CLIENT_OBJS=')[1].split('CLIENT_PCH=')[0]
    files = [SRC / (name + '.cpp') for name in re.findall(r'([\w/]+)\.o', objects)]
    files.extend(ROOT / 'source/enet' / (name + '.c') for name in
                 'callbacks compress host list packet peer protocol unix'.split())
    return files


def current(out, profile):
    stampfile = out / "profile"
    if not stampfile.is_file() or stampfile.read_text() != profile:
        return False
    outputs = [out / ('game.' + ext) for ext in ('js', 'wasm', 'data')]
    outputs.append(out / 'blackwood.svg')
    if profile == 'player':
        outputs.extend(out / name for _, _, name in town.variants())
    if not all(p.is_file() and p.stat().st_size > 0 for p in outputs):
        return False
    stamp = min(p.stat().st_mtime_ns for p in outputs)
    inputs = [*sources(), *SRC.rglob('*.h'), *(ROOT / 'source/enet/include').rglob('*.h'),
              SRC / 'Makefile', HERE / 'controls.cfg', ROOT / 'web/build/client-config.json',
              *(ROOT / 'tools/content').rglob('*.py'), *(ROOT / 'web/solo').glob('*.py'),
              *(ROOT / 'assets/manifests').glob('*'),
              *(farmhand.skin_path(name) for name in (*farmhand.VARIANTS, *farmhand.PREDATORS)),
              *(source for source, _ in pack_inputs(profile == 'local'))]
    if profile == 'local':
        inputs.append(ROOT / 'bot/waypoints/ac_desert.wpt')
    return all(p.is_file() and p.stat().st_mtime_ns <= stamp for p in inputs)


def compile_objects(out, authority=False):
    layout = out / 'checkpoint_layout.h'
    models = ', '.join(f'"outbreak/{name}"' for name in farmhand.VARIANTS)
    data = checkpoint.layout() + f'static const char *const walker_models[] = {{{models}}};\n'
    if not layout.exists() or layout.read_text() != data:
        layout.write_text(data)
    cfg = Path(__file__)
    headers = [*SRC.rglob('*.h'), *(ROOT / 'source/enet/include').rglob('*.h'), cfg, layout, SRC / 'Makefile', ROOT / 'web/build/client-config.json']
    stamp = max(p.stat().st_mtime_ns for p in headers)

    def compile_one(src):
        cpp = src.suffix == '.cpp'
        obj = out / (str(src.relative_to(ROOT)).replace('/', '_') + '.o')
        extra = []
        if authority and src.name in ('main.cpp', 'worldio.cpp', 'server.cpp', 'physics.cpp'):
            obj = out / ('authority_' + obj.name)
            extra.append('-DOUTBREAK_AUTHORITY')
        if obj.exists() and obj.stat().st_mtime_ns > max(stamp, src.stat().st_mtime_ns):
            return obj
        flags = CFG['common_cxx'] + PORTS if cpp else CFG['common_c']
        # Match the native Makefile for the renderer's shared model cache.
        if src == SRC / 'rendermodel.cpp':
            flags = [*flags, '-fno-strict-aliasing']
        cmd = ['em++' if cpp else 'emcc', *flags, '-DOUTBREAK_BROWSER_SOLO', *extra,
               '-I' + str(out), '-Isource/src', '-Isource/src/bot', '-Isource/enet/include',
               '-c', str(src), '-o', str(obj)]
        subprocess.run(cmd, cwd=ROOT, check=True)
        return obj

    files = sources()
    print('Compiling browser client and embedded server…', flush=True)
    objects = [compile_one(files[0])]  # warm Emscripten ports before parallel jobs
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(os.cpu_count() or 2, 4)) as pool:
        objects.extend(pool.map(compile_one, files[1:]))
    return objects


def build_fixture(source, dest, cache):
    """Link a headless test room with a fixture that includes server.cpp."""
    cache.mkdir(parents=True, exist_ok=True)
    objects = compile_objects(cache, authority=True)
    server = objects.index(cache / 'authority_source_src_server.cpp.o')
    objects[server] = dest.with_suffix('.o')
    subprocess.run(['em++', *CFG['common_cxx'], *PORTS, '-DOUTBREAK_BROWSER_SOLO', '-DOUTBREAK_AUTHORITY',
                    '-I'+str(cache), '-Isource/src', '-Isource/src/bot', '-Isource/enet/include',
                    '-c', str(source), '-o', str(objects[server])], cwd=ROOT, check=True)
    subprocess.run(['em++', *map(str, objects), *PORTS, *CFG['link'], '-sMODULARIZE=1',
                    '-sENVIRONMENT=node', '-sINVOKE_RUN=0', '-sEXPORTED_RUNTIME_METHODS=FS',
                    '-o', dest.name], cwd=dest.parent, check=True)


def build(out, profile):
    engine = revision('source/src', 'source/enet', 'web/build/client-config.json',
                      'web/solo/*.py', 'tools/content', 'assets', 'apps/player/controls.cfg')
    out.mkdir(parents=True, exist_ok=True)
    (out / 'profile').unlink(missing_ok=True)
    objects = compile_objects(out)
    with tempfile.TemporaryDirectory(dir=out) as stage:
        pack = Path(stage) / 'pack'
        assets(pack, out / 'blackwood.svg', profile == 'local')
        # Emscripten embeds the output filename in its preload bookkeeping.
        # A relative name keeps cache and temporary paths out of public JS.
        subprocess.run(['em++', *map(str, objects), *PORTS, *CFG['link'],
                        '--profiling-funcs', '--preload-file', str(pack) + '@/outbreak', '-o', 'game.js'],
                       cwd=out, check=True)
    # Stamp the actual cached bundle. A later checkout may serve newer JS.
    binary = hashlib.sha256((out / 'game.wasm').read_bytes()).hexdigest()[:12]
    with (out / 'game.js').open('a') as js:
        js.write('\nglobalThis.soloEngineBuild=' + json.dumps(engine + ' wasm ' + binary) + ';\n')
    (out / 'profile').write_text(profile)
    print('Browser build ready.', flush=True)


if __name__ == '__main__':
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('--profile', choices=('local', 'player'), default='local')
    parser.add_argument('--current', action='store_true')
    args = parser.parse_args()
    directory = args.directory.resolve()
    if args.current:
        sys.exit(0 if current(directory, args.profile) else 1)
    build(directory, args.profile)
