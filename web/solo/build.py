"""Compile the solo profile of the existing browser client into a local cache."""
import checkpoint
import concurrent.futures
from collections import deque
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
    """Compile the stock cube_bot v2 directed graph to a next-hop table."""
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
    count = len(points)
    if not 0 < count <= 2048:
        raise ValueError('Route count outside browser limits')
    with dest.open('wb') as out:
        out.write(struct.pack('<I', count))
        for pos in points:
            out.write(struct.pack('<3f', *pos))
        for start in range(count):
            first = [-1] * count
            first[start] = start
            queue = deque([start])
            while queue:
                current = queue.popleft()
                for nxt in graph[current]:
                    if first[nxt] < 0:
                        first[nxt] = nxt if current == start else first[current]
                        queue.append(nxt)
            out.write(struct.pack('<%dh' % count, *first))


def assets(pack):
    # Stage only shipped game data. Never preload personal config, logs or profiles.
    shutil.copytree(ROOT / 'web/assets/original/pack-root', pack)
    for folder in ['textures', 'models', 'misc', 'crosshairs']:
        shutil.copytree(ROOT / 'packages' / folder, pack / 'packages' / folder,
                        dirs_exist_ok=True, ignore=shutil.ignore_patterns('.DS_Store', 'custom'))
    for file in ['packages/maps/official/ac_desert.cgz', 'config/default_map_settings.cfg']:
        (pack / file).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / file, pack / file)
    routes(pack / 'desert.routes')
    write_routes(pack / 'checkpoint.routes', *checkpoint.generate(pack / 'packages/maps'))
    cfg = pack / 'config/browser.cfg'
    controls = (HERE / 'controls.cfg').read_text()
    cfg.write_text(cfg.read_text().replace('isolatecontext MAPCFG', controls + '\nisolatecontext MAPCFG'))


def current(out):
    outputs = [out / ('game.' + ext) for ext in ('js', 'wasm', 'data')]
    if not all(p.is_file() and p.stat().st_size > 0 for p in outputs):
        return False
    stamp = min(p.stat().st_mtime_ns for p in outputs)
    inputs = [*sources(), *SRC.rglob('*.h'), *(ROOT / 'source/enet/include').rglob('*.h'),
              SRC / 'Makefile', HERE / 'controls.cfg', HERE / 'checkpoint.py', HERE / 'build.py', ROOT / 'web/build/client-config.json',
              ROOT / 'config/default_map_settings.cfg', ROOT / 'bot/waypoints/ac_desert.wpt',
              ROOT / 'packages/maps/official/ac_desert.cgz']
    for folder in ['textures', 'models', 'misc', 'crosshairs']:
        inputs.extend((ROOT / 'packages' / folder).rglob('*'))
    inputs.extend((ROOT / 'web/assets/original/pack-root').rglob('*'))
    return all(p.stat().st_mtime_ns <= stamp for p in inputs if p.is_file())


def build(out):
    out.mkdir(parents=True, exist_ok=True)
    layout = out / 'checkpoint_layout.h'
    data = checkpoint.layout()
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
        assets(pack)
        subprocess.run(['em++', *map(str, objects), *PORTS, *CFG['link'],
                        '--preload-file', str(pack) + '@/outbreak', '-o', str(out / 'game.js')],
                       cwd=ROOT, check=True)
    print('Browser build ready.', flush=True)


if __name__ == '__main__':
    directory = Path(sys.argv[1]).resolve()
    if '--current' in sys.argv:
        sys.exit(0 if current(directory) else 1)
    build(directory)
