"""Check the generated Blackwood MD3 meshes with python3 -B -m unittest tests/solo/infected_detail_test.py."""
from pathlib import Path
from struct import unpack_from, iter_unpack
from tempfile import TemporaryDirectory
from unittest import TestCase, main

from tools.content import farmhand
from tools.content.catalog import INFECTED


class InfectedDetail(TestCase):
    def test_models(self):
        with TemporaryDirectory() as tmp:
            for variant in (*farmhand.VARIANTS, *farmhand.PREDATORS, 'crawler'):
                folder = Path(tmp) / variant
                farmhand.build(folder, variant)
                base = (folder / 'md3.cfg').read_text().splitlines()
                if variant in farmhand.VARIANTS:
                    self.assertRegex('\n'.join(base), r'(?m)^md3anim "land" \d+ 24 26\.667$')
                levels = 4 if variant in farmhand.VARIANTS or variant == 'crawler' else 1 if variant == 'apex' else 3
                self.assertEqual(len(list(folder.glob('lod*'))), levels - 1)
                for level in range(levels):
                    with self.subTest(variant=variant, level=level):
                        path = folder / f'lod{level}' if level else folder
                        config = (path / 'md3.cfg').read_text().splitlines()
                        self.assertEqual(config[2:], base[2:])
                        expected = INFECTED['crawlerSkin'] if variant == 'crawler' else variant
                        skin = (path / config[1].split()[-1]).resolve()
                        self.assertEqual(skin, Path(tmp) / expected / 'skin.png')
                        self.assertTrue(skin.is_file())
                        data = (path / 'tris.md3').read_bytes()
                        self.assertEqual(data[:4], b'IDP3')
                        offset = unpack_from('<i', data, 100)[0]
                        surface = memoryview(data)[offset:]
                        _, frames, _, vertices, triangles, start, _, uv, poses, end = unpack_from('<10i', surface, 68)
                        self.assertEqual(frames, (len(base) - 4) * farmhand.FRAMES)
                        self.assertEqual(triangles, (2824, 1288, 560, 260)[level])
                        self.assertEqual(len(surface), end)
                        self.assertEqual(end - poses, frames * vertices * 8)
                        self.assertEqual(uv - start, 12 * triangles)
                        for face in iter_unpack('<3i', surface[start:uv]):
                            self.assertTrue(0 <= min(face) and max(face) < vertices and len(set(face)) == 3)
                        for u, v in iter_unpack('<2f', surface[uv:poses]):
                            self.assertTrue(0 <= u <= 1 and 0 <= v <= 1)


if __name__ == '__main__':
    main()
