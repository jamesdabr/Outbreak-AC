"""The public Solo files shared by the local HTTP handler and static exporter."""
import json
from pathlib import Path

from .solo_version import revision
from tools.content.survivor import preview
from tools.content.catalog import ROSTERS, sprite_paths
from tools.content import town

ROOT = Path(__file__).resolve().parents[2]
HERE = ROOT / 'apps/player'
PACKAGES = HERE.parents[1] / 'packages'
SCORE = ('apex', 'brute', 'death', 'exit', 'gather', 'horde', 'menu', 'pursuit',
         'run', 'screamer', 'stalker', 'surge')
RADIO = ('betrayal', 'board', 'cache', 'confirmed', 'defend', 'gather', 'intel',
         'minute', 'ops', 'rogue', 'salvage', 'ten', 'threatBlue', 'threatGold',
         'threatGreen', 'threatRed', 'three', 'two')


def site_routes(bundle, *, local=False):
    routes = {
        '/': (HERE / 'index.html', 'text/html; charset=utf-8'),
        '/blackwood.svg': (bundle / 'blackwood.svg', 'image/svg+xml'),
        '/game.js': (bundle / 'game.js', 'application/javascript'),
        '/game.wasm': (bundle / 'game.wasm', 'application/wasm'),
        '/game.data': (bundle / 'game.data', 'application/octet-stream'),
        '/notices/player-model.txt': (PACKAGES / 'models/playermodels/license.txt', 'text/plain; charset=utf-8'),
        '/notices/weapon-models.txt': (PACKAGES / 'models/weapons/license.txt', 'text/plain; charset=utf-8'),
    }
    if local:
        routes['/checkpoint.svg'] = (HERE / 'checkpoint.svg', 'image/svg+xml')
        routes['/desert.jpg'] = (PACKAGES / 'maps/official/preview/ac_desert.jpg', 'image/jpeg')
    else:
        for _, _, name in town.variants():
            routes['/' + name] = (bundle / name, 'application/octet-stream')
    for module in ('touch', 'gunfire', 'combat', 'radio', 'music', 'telemetry', 'graphics', 'field', 'director',
                   'netcode', 'presentation', 'outfit', 'skins', 'locker', 'town', 'coop'):
        routes[f'/{module}.js'] = (HERE / f'{module}.js', 'application/javascript')

    for sample in ('usp', 'auto', 'carbine', 'shotgun', 'sub', 'sniper', 'grenade_pull', 'grenade_throw', 'grenade_exp'):
        routes[f'/weapon/{sample}.ogg'] = (PACKAGES / 'audio/weapon' / f'{sample}.ogg', 'audio/ogg')

    # Do not publish unreferenced takes or soundtrack previews.
    for folder, tracks in [('score', SCORE), ('radio', RADIO)]:
        for name in tracks:
            routes[f'/{folder}/{name}.ogg'] = (HERE / folder / f'{name}.ogg', 'audio/ogg')
    if not local:
        notices = ROOT / 'web/build/notices'
        for name in ('assaultcube-source', 'cube-bots', 'cube-source', 'emscripten', 'enet',
                     'libpng', 'ogg', 'sdl2-image', 'sdl2', 'vorbis', 'zlib'):
            routes[f'/notices/{name}.txt'] = (notices / (name + '.txt'), 'text/plain; charset=utf-8')
        routes['/notices/packages.txt'] = (ROOT / 'docs/package_copyrights.txt', 'text/plain; charset=utf-8')
    for sprite in sprite_paths():
        routes['/sprites/' + sprite.name] = (sprite, 'image/png')
    return routes


def response_prefix(url):
    if url == '/town.js':
        config = dict(seeds=town.SEEDS, standard=town.DEFAULT,
                      orders=town.ORDERS, districts=town.cp.DISTRICTS)
        return ('globalThis.blackwoodTown=' + json.dumps(config) + ';\n').encode()
    if url == '/locker.js':
        models = json.dumps(preview(PACKAGES / 'models'), separators=(',', ':'))
        return ('globalThis.lockerModels=' + models + ';\n').encode()
    # Keep the web revision separate from the cached engine stamp in game.js.
    if url == '/director.js':
        return ('globalThis.outbreakRosters = Object.freeze(' + json.dumps(ROSTERS) + ');\n').encode()
    if url != '/field.js':
        return b''
    web = revision('apps/player', 'tools/local', 'assets/manifests',
                   'web/solo/site_files.py', 'web/solo/solo_version.py')
    return ('globalThis.soloWebBuild=' + json.dumps(web) + ';\n').encode()
