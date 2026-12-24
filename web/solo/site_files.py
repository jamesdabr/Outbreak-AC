"""The public Solo files shared by the local HTTP handler and static exporter."""
import json
from pathlib import Path

from solo_version import revision

HERE = Path(__file__).resolve().parent
PACKAGES = HERE.parents[1] / 'packages'
SCORE = ('apex', 'brute', 'death', 'exit', 'gather', 'horde', 'menu', 'pursuit',
         'run', 'screamer', 'stalker')
RADIO = ('betrayal', 'board', 'cache', 'confirmed', 'defend', 'gather', 'intel',
         'minute', 'ops', 'rogue', 'salvage', 'ten', 'threatBlue', 'threatGold',
         'threatGreen', 'threatRed', 'three', 'two')


def site_routes(bundle):
    routes = {
        '/': (HERE / 'index.html', 'text/html; charset=utf-8'),
        '/blackwood.svg': (bundle / 'blackwood.svg', 'image/svg+xml'),
        '/checkpoint.svg': (HERE / 'checkpoint.svg', 'image/svg+xml'),
        '/desert.jpg': (PACKAGES / 'maps/official/preview/ac_desert.jpg', 'image/jpeg'),
        '/game.js': (bundle / 'game.js', 'application/javascript'),
        '/game.wasm': (bundle / 'game.wasm', 'application/wasm'),
        '/game.data': (bundle / 'game.data', 'application/octet-stream'),
    }
    for module in ('gunfire', 'combat', 'radio', 'music', 'telemetry', 'graphics', 'field', 'director'):
        routes[f'/{module}.js'] = (HERE / f'{module}.js', 'application/javascript')

    for sample in ('usp', 'auto', 'carbine', 'shotgun', 'sub', 'sniper', 'grenade_pull', 'grenade_throw', 'grenade_exp'):
        routes[f'/weapon/{sample}.ogg'] = (PACKAGES / 'audio/weapon' / f'{sample}.ogg', 'audio/ogg')

    # Do not publish unreferenced takes or soundtrack previews.
    for folder, tracks in [('score', SCORE), ('radio', RADIO)]:
        for name in tracks:
            routes[f'/{folder}/{name}.ogg'] = (HERE / folder / f'{name}.ogg', 'audio/ogg')
    return routes


def response_prefix(url):
    # Keep the web revision separate from the cached engine stamp in game.js.
    if url != '/field.js':
        return b''
    web = revision('web/solo/*.js', 'web/solo/index.html', 'web/solo/serve.py',
                   'web/solo/site_files.py', 'web/solo/solo_version.py')
    return ('globalThis.soloWebBuild=' + json.dumps(web) + ';\n').encode()
