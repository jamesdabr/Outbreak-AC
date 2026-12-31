"""Stage the selected game profile with explicit inputs and stable virtual paths."""
from pathlib import Path
import shutil
import struct

from . import checkpoint, farmhand, survivor, town
from .catalog import MANIFESTS, ROOT, ROSTERS

BASE = Path('web/assets/original/pack-root')


def inputs(local):
    """Apply the original pack first, then overwrite aliases with stock resources."""
    for name in (['blackwood', 'local-extra'] if local else ['blackwood']):
        for line in (MANIFESTS / (name + '.txt')).read_text().splitlines():
            relative = Path(line)
            if relative.is_absolute() or '..' in relative.parts or not line:
                raise ValueError(f'Unsafe asset path: {line}')
            source = ROOT / relative
            if source.resolve() != source or not source.is_file() or not source.stat().st_size:
                raise ValueError(f'Missing, empty or linked asset: {line}')
            target = relative.relative_to(BASE) if relative.is_relative_to(BASE) else relative
            yield source, target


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
    dest.write_bytes(route_bytes(points,graph))


def route_bytes(points, graph):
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
    return b''.join([struct.pack('<II', count, len(edges)),
                     *(struct.pack('<3f', *pos) for pos in points),
                     struct.pack(f'<{len(offsets)}I', *offsets),
                     struct.pack(f'<{len(edges)}h', *edges)])


def blackwood(pack, overview=None):
    """Build the same collision map and route graph for both sides of a room."""
    site, district, points, graph = town.generate(*town.DEFAULT)
    folder = pack / 'packages/maps'
    folder.mkdir(parents=True, exist_ok=True)
    (folder / 'blackwood_checkpoint.cgz').write_bytes(site.encode())
    write_routes(pack / 'checkpoint.routes', points, graph)
    if overview is not None:
        checkpoint.write_materials(folder)
        overview.write_text(site.overview(), encoding='utf8')
        (pack / 'town.mesh').write_bytes(district.mesh())


def assets(pack, overview, local):
    if ROSTERS != {'squads': sum(map(len, checkpoint.STARTS)), 'rogues': len(checkpoint.ROGUE_STARTS)}:
        raise ValueError('Roster sizes must match the generated map')
    for source, dest in sorted(inputs(local), key=lambda item: not item[0].is_relative_to(ROOT / BASE)):
        path = pack / dest
        path.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, path)
    for variant in (*farmhand.VARIANTS, *farmhand.PREDATORS, 'crawler'):
        farmhand.build(pack / 'packages/models/outbreak' / variant, variant)
    survivor.build(pack / "packages/models")
    if local:
        routes(pack / 'desert.routes')
    blackwood(pack, overview)
    if not local:
        # Static hosts need no generation service. Download an alternate
        # district only when the player changes the CPU match settings.
        for seed, density, name in town.variants():
            (overview.parent / name).write_bytes(town.bundle(seed,density))
    cfg = pack / 'config/browser.cfg'
    controls = (ROOT / 'apps/player' / 'controls.cfg').read_text()
    cfg.write_text(cfg.read_text().replace('isolatecontext MAPCFG', controls + '\nisolatecontext MAPCFG'))
