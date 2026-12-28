"""Run with python3 -B -m unittest tests/solo/checkpoint_rogues_test.py."""
import math
from itertools import combinations
from unittest import TestCase, main

from tools.content import checkpoint as c


class BlackwoodRogues(TestCase):
    def test_independent_starts(self):
        site = c.Site()
        site.build()
        nodes, edges = site.routes()
        open_nodes = {p[:2] for i, p in enumerate(nodes) if len(edges[i]) == 4}
        ordinary = site.entities[:-sum(map(len, c.CACHE_OFFSETS))]
        guns = [e[:2] for e in map(c.ENTITY.unpack, ordinary) if e[4] in (c.PISTOL, c.RIFLE, c.SNIPER)]
        pads = [p[:2] for p in c.ROGUE_STARTS]
        self.assertEqual(len(pads), 32)
        self.assertTrue(set(pads) <= open_nodes)
        self.assertGreater(min(math.dist(a, b) for a, b in combinations(pads, 2)), 120)
        for p in pads:
            self.assertGreater(min(math.dist(p, e[:2]) for e in c.EXITS), 100)
            self.assertTrue(24 <= min(math.dist(p, gun) for gun in guns) <= 110, p)


if __name__ == '__main__':
    main()
