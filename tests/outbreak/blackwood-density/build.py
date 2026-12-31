"""Build isolated Highway Gate variants and a local headless encounter runner."""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.path.insert(0, str(ROOT))
from tools.content import checkpoint as city
from tools.content.pack import write_routes
from web.solo.build import build_fixture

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
    build_fixture(HERE / 'fixture.cpp', folder / 'density-engine.cjs', cache)


def motor_works(folder, seed):
    """Regular town bundles. Use identical Rail Yard approaches and crowd origins."""
    from tools.content import town
    if town.order(seed)[3]!=3:
        raise ValueError('The Rail Yard study needs Motor Works in the southeast. Use seed 173.')
    shared = None
    coverage = {}
    pads = {(x+dx, y) for x in (704,764,824) for dx in (0,6) for y in (852,858)}
    for density in town.DENSITIES:
        site, _, points, edges = town.generate(seed, density)
        ground = {(x,y) for x,y,z in points if z==2}
        if not pads <= ground:
            raise ValueError(f'Obstructed survivor pad in {density}: {pads-ground}')
        allowed = {(x,y) for x,y in ground if 680<=x<=836 and 522<=y<=792}
        shared = allowed if shared is None else shared & allowed
        coverage[density] = round(town.stats(site)[1]*100,2)
        (folder/f'{density}.cgz').write_bytes(site.encode())
        write_routes(folder/f'{density}.routes',points,edges)
    if len(shared)<max(LOADS):
        raise ValueError('Insufficient shared origins on the freight approach')
    (folder/'layouts.json').write_text(json.dumps(dict(coverage=coverage,origins=sorted(shared),
                                                      exit=city.EXITS[2][:2])))
    return coverage
