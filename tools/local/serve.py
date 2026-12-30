"""Serve the local game, debug controls and loopback lobby."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from html import escape
from io import BytesIO
from tools.content.catalog import WALKERS
from web.solo.site_files import response_prefix, site_routes
from .lobby import Lobby
import json
import errno
from functools import lru_cache
from threading import Lock
import struct
import shutil
import sys
import webbrowser

routes = site_routes(Path(sys.argv[1]), local=True)
routes['/lobby.js'] = (Path(__file__).with_name('lobby.js'), 'application/javascript')
routes['/town.js'] = (Path(__file__).with_name('town.js'), 'application/javascript')
lobby = Lobby()
town_lock = Lock()


@lru_cache(maxsize=3)
def town_pack(seed, density):
    from tools.content.town import files
    parts, count, coverage = files(seed,density)
    return struct.pack('<4I', *(len(part) for part in parts)) + b''.join(parts), count, coverage


def preview_menu(page):
    options = ''.join(f'<option value="{name}">{escape(spec["label"])}</option>'
                      for name, spec in WALKERS.items())
    return page.replace('<!-- walker-options -->', options).encode()


class Handler(BaseHTTPRequestHandler):
    def do_POST(self):
        if (self.path not in ('/lobby','/town') or self.headers.get('Host') != address
                or self.headers.get('Origin') != 'http://' + address
                or self.headers.get_content_type() != 'application/json'):
            return self.send_error(403)
        try:
            length = int(self.headers.get('Content-Length', '0'))
            if not 0 < length <= 1024:
                return self.send_error(413)
            data = json.loads(self.rfile.read(length))
            if self.path == '/town':
                from tools.content.town import DENSITIES
                if (not isinstance(data,dict) or type(data.get('seed')) is not int
                        or not 0 <= data['seed'] <= 999999 or data.get('density') not in DENSITIES):
                    return self.send_error(400)
                with town_lock:
                    body, count, coverage = town_pack(data['seed'], data['density'])
                self.send_response(200)
                self.send_header('Content-Type','application/octet-stream')
                self.send_header('Content-Length',str(len(body)))
                self.send_header('X-Town-Buildings',str(count))
                self.send_header('X-Town-Coverage',f'{coverage:.1%}')
                self.send_header('Cache-Control','no-store')
                self.end_headers()
                self.wfile.write(body)
                return
            result = lobby.request(data)
            status = 200
        except (ValueError, RecursionError) as error:
            result, status = {'error': str(error)}, 400
        body = json.dumps(result).encode()
        self.send_response(status)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.headers.get('Host') != address or self.path not in routes:
            return self.send_error(404)
        file, mime = routes[self.path]
        prefix = response_prefix(self.path)
        menu = preview_menu(file.read_text()) if self.path == '/' else None
        with (BytesIO(menu) if menu is not None else file.open('rb')) as src:
            self.send_response(200)
            self.send_header('Content-Type', mime)
            self.send_header('Content-Length', str((len(menu) if menu is not None else file.stat().st_size) + len(prefix)))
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
    if '--town' in sys.argv:
        url += '#town/173/mixed'
    print('Outbreak Solo  ' + url + '   (Ctrl+C to stop)', flush=True)
    if '--no-open' not in sys.argv:
        webbrowser.open(url)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
