"""Compile the solo profile of the existing browser client into a local cache."""
from solo_version import revision
import hashlib
import checkpoint
import farmhand
import survivor
import concurrent.futures
import struct
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
CFG = json.loads((ROOT / 'web/build/client-config.json').read_text())
PORTS = [s.replace('["png"]', '["png","jpg"]') for s in CFG['ports']]
SRC = ROOT / 'source/src'


def sources():
    objects = (SRC / 'Makefile').read_text().split('CLIENT_OBJS=')[1].split('CLIENT_PCH=')[0]
    files = [SRC / (name + '.cpp') for name in re.findall(r'([\w/]+)\.o', objects)]
    files.extend(ROOT / 'source/enet' / (name + '.c') for name in
                 'callbacks compress host list packet peer protocol unix'.split())
    return files


def routes(dest):
    """Compile the stock cube_bot v2 directed graph for browser navigation."""
    data = (ROOT / 'bot/waypoints/ac_desert.wpt').read_bytes()
    tag, version, _, count, name = struct.unpack_from('<10s2xiii32s', data)
    if (tag.rstrip(b'\0'), version, count, name.rstrip(b'\0')) != (b'cube_bot', 2, 632, b'ac_desert'):
        raise ValueError('Expected the official ac_desert v2 waypoint file')
    points = [struct.unpack_from('<3f', data, 56 + i * 20) for i in range(count)]
    index = {pos: i for i, pos in enumerate(points)}
    graph = [[] for _ in points]
    offset = 56 + count * 20
    for _ in points:
        size, *pos = struct.unpack_from('<H3f', data, offset)
        offset += 14
        edges = graph[index[tuple(pos)]]
        for _ in range(size):
            edges.append(index[struct.unpack_from('<3f', data, offset)])
            offset += 12
    if offset != len(data):
        raise ValueError('Unexpected waypoint data')
    write_routes(dest, points, graph)


def write_routes(dest, points, graph):
    # Reverse adjacency lets each bot flood from its target, including on
    # Desert's directed routes. Storage grows with the number of edges.
    count = len(points)
    if not 0 < count <= 32767 or len(graph) != count:
        raise ValueError('Route count outside browser limits')
    incoming = [[] for _ in points]
    for src, neighbors in enumerate(graph):
        for dst in neighbors:
            incoming[dst].append(src)
    offsets, edges = [0], []
    for neighbors in incoming:
        edges.extend(neighbors)
        offsets.append(len(edges))
    with dest.open('wb') as out:
        out.write(struct.pack('<II', count, len(edges)))
        for pos in points:
            out.write(struct.pack('<3f', *pos))
        out.write(struct.pack(f'<{len(offsets)}I', *offsets))
        out.write(struct.pack(f'<{len(edges)}h', *edges))


def assets(pack, overview):
    # Stage only shipped game data. Never preload personal config, logs or profiles.
    shutil.copytree(ROOT / 'web/assets/original/pack-root', pack)
    for folder in ['textures', 'models', 'misc', 'crosshairs']:
        shutil.copytree(ROOT / 'packages' / folder, pack / 'packages' / folder,
                        dirs_exist_ok=True, ignore=shutil.ignore_patterns('.DS_Store', 'custom'))
    for file in ['packages/maps/official/ac_desert.cgz', 'config/default_map_settings.cfg']:
        (pack / file).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / file, pack / file)
    for variant in (*farmhand.VARIANTS, *farmhand.PREDATORS, 'crawler'):
        farmhand.build(pack / 'packages/models/outbreak' / variant, variant)
    survivor.build(pack / "packages/models")
    routes(pack / 'desert.routes')
    write_routes(pack / 'checkpoint.routes', *checkpoint.generate(pack / 'packages/maps', overview))
    cfg = pack / 'config/browser.cfg'
    controls = (HERE / 'controls.cfg').read_text()
    cfg.write_text(cfg.read_text().replace('isolatecontext MAPCFG', controls + '\nisolatecontext MAPCFG'))


def current(out):
    outputs = [out / ('game.' + ext) for ext in ('js', 'wasm', 'data')]
    outputs.append(out / 'blackwood.svg')
    if not all(p.is_file() and p.stat().st_size > 0 for p in outputs):
        return False
    stamp = min(p.stat().st_mtime_ns for p in outputs)
    inputs = [*sources(), *SRC.rglob('*.h'), *(ROOT / 'source/enet/include').rglob('*.h'),
              SRC / 'Makefile', HERE / 'controls.cfg', HERE / 'checkpoint.py', HERE / 'build.py', HERE / 'solo_version.py',
              HERE / 'farmhand.py', HERE / 'crawler.py', HERE / 'survivor.py', *(HERE / (name + ext) for name in farmhand.PREDATORS for ext in ('.py', '.png')),
              *(farmhand.skin_path(name) for name in farmhand.VARIANTS),
              HERE / 'walkers/civic.py', HERE / 'walkers/industrial.py', ROOT / 'web/build/client-config.json',
              ROOT / 'config/default_map_settings.cfg', ROOT / 'bot/waypoints/ac_desert.wpt',
              ROOT / 'packages/maps/official/ac_desert.cgz']
    for folder in ['textures', 'models', 'misc', 'crosshairs']:
        inputs.extend((ROOT / 'packages' / folder).rglob('*'))
    inputs.extend((ROOT / 'web/assets/original/pack-root').rglob('*'))
    return all(p.stat().st_mtime_ns <= stamp for p in inputs if p.is_file())


def build(out):
    engine = revision('source/src', 'source/enet', 'web/build/client-config.json',
                      'web/solo/*.py', 'web/solo/controls.cfg')
    out.mkdir(parents=True, exist_ok=True)
    layout = out / 'checkpoint_layout.h'
    models = ', '.join(f'"outbreak/{name}"' for name in farmhand.VARIANTS)
    data = checkpoint.layout() + f'static const char *const walker_models[] = {{{models}}};\n'
    if not layout.exists() or layout.read_text() != data:
        layout.write_text(data)
    cfg = HERE / 'build.py'
    headers = [*SRC.rglob('*.h'), *(ROOT / 'source/enet/include').rglob('*.h'), cfg, layout]
    stamp = max(p.stat().st_mtime_ns for p in headers)

    def compile_one(src):
        cpp = src.suffix == '.cpp'
        obj = out / (str(src.relative_to(ROOT)).replace('/', '_') + '.o')
        if obj.exists() and obj.stat().st_mtime_ns > max(stamp, src.stat().st_mtime_ns):
            return obj
        flags = CFG['common_cxx'] + PORTS if cpp else CFG['common_c']
        # Match the native Makefile for the renderer's shared model cache.
        if src == SRC / 'rendermodel.cpp':
            flags = [*flags, '-fno-strict-aliasing']
        cmd = ['em++' if cpp else 'emcc', *flags, '-DOUTBREAK_BROWSER_SOLO',
               '-I' + str(out), '-Isource/src', '-Isource/src/bot', '-Isource/enet/include',
               '-c', str(src), '-o', str(obj)]
        subprocess.run(cmd, cwd=ROOT, check=True)
        return obj

    files = sources()
    print('Compiling browser client and embedded server…', flush=True)
    objects = [compile_one(files[0])]  # warm Emscripten ports before parallel jobs
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(os.cpu_count() or 2, 4)) as pool:
        objects.extend(pool.map(compile_one, files[1:]))
    with tempfile.TemporaryDirectory(dir=out) as stage:
        pack = Path(stage) / 'pack'
        assets(pack, out / 'blackwood.svg')
        # Emscripten embeds the output filename in its preload bookkeeping.
        # A relative name keeps cache and temporary paths out of public JS.
        subprocess.run(['em++', *map(str, objects), *PORTS, *CFG['link'],
                        '--profiling-funcs', '--preload-file', str(pack) + '@/outbreak', '-o', 'game.js'],
                       cwd=out, check=True)
    # Stamp the actual cached bundle. A later checkout may serve newer JS.
    binary = hashlib.sha256((out / 'game.wasm').read_bytes()).hexdigest()[:12]
    with (out / 'game.js').open('a') as js:
        js.write('\nglobalThis.soloEngineBuild=' + json.dumps(engine + ' wasm ' + binary) + ';\n')
    print('Browser build ready.', flush=True)


if __name__ == '__main__':
    directory = Path(sys.argv[1]).resolve()
    if '--current' in sys.argv:
        sys.exit(0 if current(directory) else 1)
    build(directory)
