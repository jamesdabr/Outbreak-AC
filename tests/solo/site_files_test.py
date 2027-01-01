"""Offline packaging checks. Run with python3 -B -m unittest tests/solo/site_files_test.py."""
from pathlib import Path
import re
import tempfile
import unittest
from unittest.mock import patch

from web.solo.export_site import export_site, player_page
from web.solo.site_files import HERE, site_routes
from tools.content import town


class SiteFilesTest(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.bundle = Path(scratch.name) / 'build'
        self.bundle.mkdir()
        (self.bundle / 'profile').write_text('player')
        self.output = self.bundle.parent / 'site'
        for name in ('game.js', 'game.wasm', 'game.data', 'blackwood.svg', 'private.o', 'checkpoint_layout.h'):
            (self.bundle / name).write_bytes(name.encode())
        for _, _, name in town.variants():
            (self.bundle / name).write_bytes(name.encode())

    def test_menu_split(self):
        local = (HERE / 'index.html').read_text()
        public = player_page(local)
        for control in ('tour', 'map', 'walk', 'cues', 'tracks', 'online', 'lobby'):
            self.assertIn(f'id="{control}"', local)
            self.assertNotIn(f'id="{control}"', public)
        for control in ('start', 'squads', 'rogues', 'settings', 'sense', 'volume', 'townOptions', 'townSeed', 'density',
                        'showFps', 'logs', 'history', 'log', 'rounds', 'copyLog'):
            self.assertIn(f'id="{control}"', public)
        self.assertNotIn('lobby.js', public)
        self.assertIn('town.js', local)
        self.assertIn('town.js', public)
        self.assertNotIn('desert.jpg', public)
        self.assertNotIn('checkpoint.svg', public)
        with self.assertRaises(ValueError):
            player_page(local.replace('<!-- local:end -->', '', 1))

    def test_page_and_sound_references(self):
        routes = site_routes(self.bundle)
        scripts = re.findall(r'<script src="([^"]+)"', player_page((HERE / 'index.html').read_text()))
        self.assertEqual({url for url in routes if url.endswith('.js')},
                         {'/game.js', *('/' + name for name in scripts)})
        self.assertEqual(routes['/game.wasm'][1], 'application/wasm')
        self.assertEqual(routes['/game.data'][1], 'application/octet-stream')
        # Check the assets the browser actually requests, independently of the route list.
        titles = (HERE / 'music.js').read_text().split('const titles = {')[1].split('};')[0]
        calls = (HERE / 'radio.js').read_text().split('const calls = {')[1].split('};')[0]
        samples = (HERE / 'gunfire.js').read_text().split('for(const name of [')[1].split(']')[0]
        for folder, names in [('score', re.findall(r"(\w+):\s*'", titles)),
                              ('radio', re.findall(r'"(\w+)":', calls)),
                              ('weapon', re.findall(r"'(\w+)'", samples))]:
            self.assertEqual({f'/{folder}/{name}.ogg' for name in names},
                             {url for url in routes if url.startswith(f'/{folder}/')})

    @patch('web.solo.site_files.revision', return_value='test-version')
    def test_export_only_public_files(self, _revision):
        export_site(self.bundle, self.output)
        files = {p.relative_to(self.output).as_posix() for p in self.output.rglob('*') if p.is_file()}
        self.assertEqual(files, {url[1:] or 'index.html' for url in site_routes(self.bundle)})
        self.assertEqual((self.output / 'index.html').read_text(), player_page((HERE / 'index.html').read_text()))
        self.assertEqual((self.output / 'field.js').read_bytes(),
                         b'globalThis.soloWebBuild="test-version";\n' + (HERE / 'field.js').read_bytes())
        self.assertFalse({'desert.jpg', 'checkpoint.svg', 'lobby.js'} & files)
        self.assertEqual({name for name in files if name.endswith('.bin')},
                         {name for _, _, name in town.variants()})
        self.assertTrue({'notices/packages.txt', 'notices/enet.txt'} <= files)
        self.assertTrue({'/desert.jpg', '/checkpoint.svg'} <= site_routes(self.bundle, local=True).keys())
        self.assertFalse({'private.o', 'checkpoint_layout.h', 'build.py', 'score/Blackwood-preview.mp3'} & files)

    def test_reject_local_or_unfinished_bundle(self):
        stamp = self.bundle / 'profile'
        stamp.write_text('local')
        for case in ('local', 'unfinished'):
            if case == 'unfinished':
                stamp.unlink()
            with self.subTest(case=case), self.assertRaisesRegex(ValueError, 'player build'):
                export_site(self.bundle, self.output)
            self.assertFalse(self.output.exists())

    def test_only_registered_sprites_reach_both_builds(self):
        root = self.bundle.parent
        sprites = root / 'assets/sprites'
        sprites.mkdir(parents=True)
        marker = sprites / 'marker.png'
        marker.write_bytes(b'fixture')
        (sprites / 'draft.png').write_bytes(b'private')
        (root / 'sprites.json').write_text('["marker.png"]')
        with patch('tools.content.catalog.ROOT', root), patch('tools.content.catalog.MANIFESTS', root):
            local = site_routes(self.bundle, local=True)
            self.assertEqual(local['/sprites/marker.png'], (marker, 'image/png'))
            self.assertNotIn('/sprites/draft.png', local)
            export_site(self.bundle, self.output)
        self.assertEqual((self.output / 'sprites/marker.png').read_bytes(), marker.read_bytes())
        self.assertFalse((self.output / 'sprites/draft.png').exists())

    def test_failed_export_leaves_no_partial_site(self):
        data = self.bundle / 'game.data'
        data.write_bytes(b'')
        for case in ('empty', 'missing', 'linked'):
            if case == 'missing':
                data.unlink()
            elif case == 'linked':
                data.symlink_to(self.bundle / 'private.o')
            with self.subTest(case=case), self.assertRaises(ValueError):
                export_site(self.bundle, self.output)
            self.assertFalse(self.output.exists())

    def test_preserve_existing_destination(self):
        self.output.mkdir()
        original = self.output / 'user.txt'
        original.write_text('keep')
        with self.assertRaises(FileExistsError):
            export_site(self.bundle, self.output)
        self.assertEqual(original.read_text(), 'keep')


if __name__ == '__main__':
    unittest.main()
