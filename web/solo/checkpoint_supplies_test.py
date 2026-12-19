"""Run with python3 -B web/solo/checkpoint_supplies_test.py."""
from collections import Counter
from unittest import TestCase, main

import checkpoint as cp


class BlackwoodSupplies(TestCase):
    @classmethod
    def setUpClass(cls):
        site = cp.Site()
        site.build()
        # The generator verifies the clearance and connected route to every
        # pickup, spawn, hub and exit, including items inside buildings.
        site.routes()
        cls.pickups = [(x, y, kind) for x, y, _, _, kind, *_ in map(cp.ENTITY.unpack, site.entities)
                       if cp.PISTOL <= kind <= cp.SNIPER]

    def stock(self, center, radius):
        x, y, _ = center
        return Counter(kind for i, j, kind in self.pickups if (x-i)**2+(y-j)**2 <= radius**2)

    def test_starting_districts(self):
        self.assertEqual(len(self.pickups), 102)
        for center, starts in zip(cp.SQUADS, cp.STARTS):
            with self.subTest(center=center):
                for pad in starts:
                    self.assertFalse(self.stock(pad, 6))
                # Preserve the local player's opening approach. CPU squadmates
                # skip supplies within 26 units of that player at round start.
                self.assertEqual(self.stock(center, 26), {cp.PISTOL: 1})
                self.assertEqual(self.stock(center, 32), {cp.PISTOL: 2})
                self.assertEqual(self.stock(center, 50)[cp.GRENADE], 1)
                self.assertEqual(self.stock(center, 160),
                                 {cp.PISTOL: 4, cp.GRENADE: 1, cp.HEALTH: 1, cp.HELMET: 1})

    def test_shared_destinations(self):
        for hub in cp.HUBS:
            with self.subTest(hub=hub):
                stock = self.stock(hub, 110)
                self.assertEqual(stock[cp.RIFLE], 4)
                self.assertEqual(stock[cp.SNIPER], 1)
                self.assertEqual(stock[cp.PISTOL], 1)
                self.assertEqual(stock[cp.ARMOUR], 1)
                self.assertEqual(stock[cp.GRENADE], 1)
                self.assertGreaterEqual(stock[cp.HEALTH], 2)
                self.assertGreaterEqual(self.stock(hub, 80)[cp.RIFLE], 1)


if __name__ == '__main__':
    main()
