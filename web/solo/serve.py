"""Serve only the local solo page, its game bundle and the Desert preview."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from solo_version import revision
import json
import errno
import shutil
import sys
import webbrowser

HERE = Path(__file__).resolve().parent
bundle = Path(sys.argv[1])
routes = {
    '/': (HERE / 'index.html', 'text/html; charset=utf-8'),
    '/blackwood.svg': (bundle / 'blackwood.svg', 'image/svg+xml'),
    '/checkpoint.svg': (HERE / 'checkpoint.svg', 'image/svg+xml'),
    '/desert.jpg': (HERE.parents[1] / 'packages/maps/official/preview/ac_desert.jpg', 'image/jpeg'),
    '/gunfire.js': (HERE / 'gunfire.js', 'application/javascript'),
    '/combat.js': (HERE / 'combat.js', 'application/javascript'),
    '/radio.js': (HERE / 'radio.js', 'application/javascript'),
    '/music.js': (HERE / 'music.js', 'application/javascript'),
    '/telemetry.js': (HERE / 'telemetry.js', 'application/javascript'),
    '/graphics.js': (HERE / 'graphics.js', 'application/javascript'),
    '/field.js': (HERE / 'field.js', 'application/javascript'),
    '/director.js': (HERE / 'director.js', 'application/javascript'),
    '/game.js': (bundle / 'game.js', 'application/javascript'),
    '/game.wasm': (bundle / 'game.wasm', 'application/wasm'),
    '/game.data': (bundle / 'game.data', 'application/octet-stream'),
}

for sample in ('usp', 'auto', 'carbine', 'shotgun', 'sub', 'sniper', 'grenade_pull', 'grenade_throw', 'grenade_exp'):
    routes[f'/weapon/{sample}.ogg'] = (HERE.parents[1] / 'packages/audio/weapon' / f'{sample}.ogg', 'audio/ogg')

for folder in ('score', 'radio'):
    for track in (HERE / folder).glob('*.ogg'):
        routes[f'/{folder}/{track.name}'] = (track, 'audio/ogg')


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.headers.get('Host') != address or self.path not in routes:
            return self.send_error(404)
        file, mime = routes[self.path]
        prefix = b''
        if self.path == '/field.js':
            web = revision('web/solo/*.js', 'web/solo/index.html', 'web/solo/serve.py', 'web/solo/solo_version.py')
            prefix = ('globalThis.soloWebBuild=' + json.dumps(web) + ';\n').encode()
        with file.open('rb') as src:
            self.send_response(200)
            self.send_header('Content-Type', mime)
            self.send_header('Content-Length', str(file.stat().st_size + len(prefix)))
            self.send_header('Cache-Control', 'no-store')
            self.send_header('Cross-Origin-Resource-Policy', 'same-origin')
            self.send_header('X-Content-Type-Options', 'nosniff')
            self.end_headers()
            try:
                if prefix:
                    self.wfile.write(prefix)
                shutil.copyfileobj(src, self.wfile)
            except (BrokenPipeError, ConnectionResetError):
                pass


# Browser history is scoped to the origin, including its port.
try:
    server = ThreadingHTTPServer(('127.0.0.1', 54614), Handler)
except OSError as error:
    if error.errno != errno.EADDRINUSE:
        raise
    print('Port 54614 is busy. This session has separate Director history.')
    server = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
with server:
    address = '127.0.0.1:' + str(server.server_port)
    url = 'http://' + address + '/'
    print('Outbreak Solo  ' + url + '   (Ctrl+C to stop)', flush=True)
    if '--no-open' not in sys.argv:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
