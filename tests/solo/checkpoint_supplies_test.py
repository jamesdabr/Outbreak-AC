"""Run with python3 -B -m unittest tests/solo/checkpoint_supplies_test.py."""
from collections import Counter, deque
from functools import lru_cache
from itertools import combinations, product
from math import dist
from unittest import TestCase, main

from tools.content import checkpoint as cp
from tools.content.checkpoint_loot import AREAS, ITEMS, SHOTGUN, candidates


class BlackwoodSupplies(TestCase):
    @classmethod
    def setUpClass(cls):
        site = cp.Site()
        site.build()
        # The generator verifies the clearance and connected route to every
        # pickup, spawn, hub and exit, including items inside buildings.
        cls.nodes, cls.edges = site.routes()
        # The server indexes the final seven six-item caches by their position
        # in the pickup list. They are unavailable during ordinary scavenging.
        items = [(x, y, kind, tag) for x, y, _, _, kind, tag, *_ in map(cp.ENTITY.unpack, site.entities)
                 if cp.PISTOL <= kind <= cp.SNIPER]
        count = len(cp.CACHE_OFFSETS) * len(cp.CACHE_LOAD)
        cls.public, cls.reserved = items[:-count], items[-count:]
        cls.site = site

    def test_task_routes_from_every_pad(self):
        # Match the engine's nearest node and six-unit walkable graph. Each
        # pair must offer a first stop even to someone returning at 08:00.
        @lru_cache(None)
        def node(p):
            return min(range(len(self.nodes)), key=lambda i: dist(self.nodes[i][:2], p[:2]))

        def routes(p):
            start = node(p)
            distance = {start: 0}
            queue = deque([start])
            while queue:
                here = queue.popleft()
                for neighbor in self.edges[here]:
                    if neighbor not in distance:
                        distance[neighbor] = distance[here] + 6
                        queue.append(neighbor)
            return distance

        squad_pads = [pad for group in cp.STARTS for pad in group]
        for hub, radio in enumerate((1, 0, 3, 2)):
            supply, intel = routes(cp.HUBS[hub]), routes(cp.TERMINALS[radio])
            # At 10 units/s allow 54s from squad pads or 78s from Rogue pads.
            for pads, budget in ((squad_pads, 540), (cp.ROGUE_STARTS, 780)):
                for pad in pads:
                    self.assertLessEqual(min(supply[node(pad)], intel[node(pad)]), budget, (hub, pad))
            self.assertLessEqual(supply[node(cp.TERMINALS[hub])], 120)
        for lost in cp.EXITS:
            salvage = routes(lost)
            for exit_site in cp.EXITS:
                self.assertLessEqual(salvage[node(exit_site)], 480)

    def test_reserved_caches(self):
        centers = cp.HUBS + cp.EXITS
        self.assertEqual(len(centers), 7)
        load = (cp.RIFLE, cp.ARMOUR, cp.HEALTH, cp.SNIPER, cp.GRENADE, cp.PISTOL)
        expected = []
        for (x, y, _), offsets in zip(centers, cp.CACHE_OFFSETS, strict=True):
            for (dx, dy), kind in zip(offsets, load, strict=True):
                expected.append((x + dx, y + dy, kind, 0))
        self.assertEqual(self.reserved, expected)

    def test_server_and_map_share_one_contiguous_candidate_list(self):
        expected = [(x, y, cp.RIFLE, 3) if kind == SHOTGUN else (x, y, kind, 0)
                    for _, kind, (x, y) in candidates()]
        self.assertEqual(self.public, expected)
        block = self.site.entities[-len(expected)-len(self.reserved):-len(self.reserved)]
        self.assertEqual([(e[0], e[1], e[4], e[5]) for e in map(cp.ENTITY.unpack, block)], expected)
        limits = ', '.join(str(limit) for limit, _, _ in candidates())
        self.assertIn('loot_limits[] = {' + limits + '}', cp.layout())

    def test_each_area_distribution(self):
        self.assertEqual(len({area.name for area in AREAS}), 13)
        self.assertEqual(len({area.odds for area in AREAS}), 13)
        self.assertEqual(sum(len(list(area.rolls())) for area in AREAS), 106)
        for area in AREAS:
            with self.subTest(area=area.name):
                self.assertEqual(sum(area.odds), 100)
                self.assertTrue(area.mixed)
                for i, roll in enumerate(area.rolls()):
                    outcomes = Counter(next((k, p) for limit, k, p in roll if n < limit)
                                       for n in range(100))
                    if i < len(area.guns):
                        gun, a, b = area.guns[i]
                        self.assertNotEqual(a, b)
                        self.assertEqual(outcomes, {(gun, a): 50, (gun, b): 50})
                    else:
                        point = area.mixed[i-len(area.guns)]
                        self.assertEqual(outcomes, {(k, point): n for k, n in zip(ITEMS, area.odds) if n})

    def test_interiors_and_separation(self):
        slots = []
        for area in AREAS:
            for roll in area.rolls():
                positions = {p for _, _, p in roll}
                for x, y in positions:
                    self.assertNotEqual(self.site.cells[y][x][5], cp.SKY, (area.name, x, y))
                slots.append(positions)
        # Two simultaneous ordinary drops never share a pickup radius.
        for left, right in combinations(slots, 2):
            self.assertGreaterEqual(min(dist(a, b) for a, b in product(left, right)), 9)

    def test_starting_districts(self):
        for name, center, starts in zip(cp.DISTRICTS, cp.SQUADS, cp.STARTS):
            area = next(a for a in AREAS if a.name == name)
            with self.subTest(area=name):
                self.assertEqual([k for k, _, _ in area.guns], [cp.PISTOL]*4)
                for _, a, b in area.guns:
                    for pos in (a, b):
                        self.assertLessEqual(dist(pos, center[:2]), 160)
                        self.assertGreater(min(dist(pos, pad[:2]) for pad in starts), 6)


if __name__ == '__main__':
    main()
