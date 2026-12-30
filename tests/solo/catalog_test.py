import copy
import re
import unittest
from unittest.mock import patch

from tools.content import checkpoint
from tools.content.catalog import INFECTED, ROOT, ROSTERS, WALKERS, read_walkers, sprite_paths
from tools.content.pack import inputs


class CatalogTests(unittest.TestCase):
    def test_seats_match_spawns(self):
        self.assertEqual(ROSTERS, {'rogues': len(checkpoint.ROGUE_STARTS),
                                  'squads': sum(map(len, checkpoint.STARTS))})

    def test_profiles(self):
        player = {str(dest) for _, dest in inputs(False)}
        local = {str(dest) for _, dest in inputs(True)}
        self.assertLess(player, local)
        self.assertIn('packages/maps/official/ac_desert.cgz', local - player)
        self.assertFalse(any('ac_desert' in path for path in player))
        for name in checkpoint.TEXTURES:
            if not name.startswith('outbreak/'):
                self.assertIn('packages/textures/' + name, player)
        for face in ['bk', 'dn', 'ft', 'lf', 'rt', 'up']:
            self.assertIn(f'packages/textures/skymaps/steini/steini4_{face}.jpg', player)

    def test_mission_props_and_credits(self):
        # These only load when recon and the siren appear, four minutes in.
        missions = (ROOT / 'source/src/solomissions.h').read_text()
        names = re.findall(r'rendermodel\(\s*"(mapmodels/[^"]+)"', missions)
        self.assertTrue(names)
        expected = set()
        for name in names:
            folder = ROOT / 'packages/models' / name
            self.assertTrue((folder / 'md3.cfg').is_file(), name)
            expected.update(p for p in folder.iterdir() if p.is_file())
            author = name.split('/')[1]
            expected.add(ROOT / 'packages/models/mapmodels' / author / 'license.txt')
        shipped = {source for source, dest in inputs(False) if 'mapmodels' in dest.parts}
        self.assertEqual(shipped, expected)

    def test_order_and_unique_ids(self):
        catalog = copy.deepcopy(INFECTED)
        variant = dict(catalog['walkers'][0], id='new_walker', label='New Walker')
        catalog['walkers'].append(variant)
        self.assertEqual(list(read_walkers(catalog)), [*WALKERS, 'new_walker'])
        for invalid in ('new_walker', 'crawler', 'brute', '../outside'):
            catalog['walkers'].append(dict(variant, id=invalid))
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                read_walkers(catalog)
            catalog['walkers'].pop()

    def test_sprites(self):
        with patch('pathlib.Path.read_text', return_value='["marker.png"]'):
            self.assertEqual(list(sprite_paths()), [ROOT / 'assets/sprites/marker.png'])
        with patch('pathlib.Path.read_text', return_value='["../private.png"]'):
            with self.assertRaises(ValueError):
                list(sprite_paths())

    def test_encounter_needs_escort_models(self):
        with self.assertRaisesRegex(ValueError, 'Screamer'):
            read_walkers(dict(INFECTED, walkers=INFECTED['walkers'][:2]))


if __name__ == '__main__':
    unittest.main()
