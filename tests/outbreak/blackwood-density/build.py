"""Build isolated Highway Gate variants and a local headless encounter runner."""
import json
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT))
from tools.content import checkpoint as city
from tools.content.pack import write_routes
from web.solo.build import CFG, PORTS, compile_objects

WIDTHS = {'open': 12, 'blocks': 30, 'dense': 48}
PLAYERS = (4, 8, 12)
LOADS = (0, 12, 36, 72)
GATE = (512, 456)
PADS = {(512+lane*54+dx, y) for lane in (-1, 0, 1) for dx in (0, 6) for y in (558, 564)}


def district(width):
    site = city.Site()
    site.build()
    # Replace the same 144 x 144 patch in each fixture. Remove old props
    # and clips inside it, preserving loot, anchors and the surrounding city.
    def inside(x, y):
        return 440 <= x < 584 and 432 <= y < 576

    def keep(entity):
        x, y, _, _, kind, *_ = city.ENTITY.unpack(entity)
        return kind not in (10, 15) or not inside(x, y)

    site.entities = list(filter(keep, site.entities))
    site.blocked = {p for p in site.blocked if not inside(*p)}
    site.rect(440, 432, 144, 144, city.ROAD)
    for x in (476, 548):
        for y, depth in ((436, 12), (462, 18), (504, 32)):
            site.rect(x-width//2, y, width, depth, city.TIN, 16, city.BLOCK)
        # Identical through-passages under the southern shopfronts. Only
        # the width of the surrounding solid footprints changes.
        site.rect(x-4, 504, 8, 32, city.CONCRETE, ceiling=12)
    for x, y in ((504, 480), (514, 516)):
        site.rect(x, y, 6, 12, city.CRATE, 6)
    return site


def maps(folder):
    candidates = None
    coverage = {}
    for name, width in WIDTHS.items():
        site = district(width)
        points, edges = site.routes()
        # The map generator floods from Highway Gate. Keep spawns on that
        # connected component in ALL layouts, independent of the load.
        reachable = {(x, y) for x, y, _ in points}
        if not (PADS | {GATE}) <= reachable:
            raise ValueError(f'{name} blocks a survivor pad or the exit')
        allowed = {(x, y) for x, y in reachable if 446 <= x <= 578 and 438 <= y <= 534
                   and (x-512)**2+(y-456)**2 >= 12**2}
        candidates = allowed if candidates is None else candidates & allowed
        occupied = sum(site.cells[y][x][1] > 0 for y in range(432, 576) for x in range(440, 584))
        coverage[name] = round(100*occupied/144**2, 2)
        (folder / f'{name}.cgz').write_bytes(site.encode())
        write_routes(folder / f'{name}.routes', points, edges)
    if len(candidates) < max(LOADS) or not coverage['open'] < coverage['blocks'] < coverage['dense']:
        raise ValueError('Invalid matched geometry or insufficient shared Walker origins')
    (folder / 'layouts.json').write_text(json.dumps(dict(coverage=coverage, origins=sorted(candidates))))
    return coverage


def engine(folder, cache):
    cache.mkdir(parents=True, exist_ok=True)
    objects = compile_objects(cache, authority=True)
    # Compile the real server once with fixture entry points in scope.
    server = objects.index(cache / 'authority_source_src_server.cpp.o')
    objects[server] = folder / 'fixture.o'
    subprocess.run(['em++', *CFG['common_cxx'], *PORTS, '-DOUTBREAK_BROWSER_SOLO', '-DOUTBREAK_AUTHORITY',
                    '-I'+str(cache), '-Isource/src', '-Isource/src/bot', '-Isource/enet/include',
                    '-c', str(HERE / 'fixture.cpp'), '-o', str(objects[server])], cwd=ROOT, check=True)
    subprocess.run(['em++', *map(str, objects), *PORTS, *CFG['link'], '-sMODULARIZE=1',
                    '-sENVIRONMENT=node', '-sINVOKE_RUN=0', '-sEXPORTED_RUNTIME_METHODS=FS',
                    '-o', 'density-engine.cjs'], cwd=folder, check=True)
