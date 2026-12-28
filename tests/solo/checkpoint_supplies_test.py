"""Run with python3 -B -m unittest tests/solo/checkpoint_supplies_test.py."""
from collections import Counter
from unittest import TestCase, main

from tools.content import checkpoint as cp


class BlackwoodSupplies(TestCase):
    @classmethod
    def setUpClass(cls):
        site = cp.Site()
        site.build()
        # The generator verifies the clearance and connected route to every
        # pickup, spawn, hub and exit, including items inside buildings.
        site.routes()
        # The server indexes the final seven six-item caches by their position
        # in the pickup list. They are unavailable during ordinary scavenging.
        items = [(x, y, kind, tag) for x, y, _, _, kind, tag, *_ in map(cp.ENTITY.unpack, site.entities)
                 if cp.PISTOL <= kind <= cp.SNIPER]
        count = len(cp.CACHE_OFFSETS) * len(cp.CACHE_LOAD)
        public, cls.reserved = items[:-count], items[-count:]
        # The V-19 shares the rifle entity kind and carries weapon ID 3 in attr2.
        cls.shotguns, cls.pickups = [], []
        for x, y, kind, tag in public:
            if (kind, tag) == (cp.RIFLE, 3):
                cls.shotguns.append((x, y))
            else:
                cls.pickups.append((x, y, kind))

    def test_reserved_caches(self):
        centers = cp.HUBS + cp.EXITS
        self.assertEqual(len(centers), 7)
        load = (cp.RIFLE, cp.ARMOUR, cp.HEALTH, cp.SNIPER, cp.GRENADE, cp.PISTOL)
        expected = []
        for (x, y, _), offsets in zip(centers, cp.CACHE_OFFSETS, strict=True):
            for (dx, dy), kind in zip(offsets, load, strict=True):
                expected.append((x + dx, y + dy, kind, 0))
        self.assertEqual(self.reserved, expected)

    def test_public_shotguns(self):
        self.assertCountEqual(self.shotguns, [(518, 276), (512, 828), (188, 510), (836, 510)])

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
