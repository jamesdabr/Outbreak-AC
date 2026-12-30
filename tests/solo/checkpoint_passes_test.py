"""Run with python3 -B -m unittest tests/solo/checkpoint_passes_test.py."""
from unittest import TestCase, main

from tools.content import checkpoint as cp


class BlackwoodPasses(TestCase):
    def test_walkers_can_climb_the_banks_from_all_sides(self):
        site = cp.Site()
        site.build()
        # A survivor near (434, 490) could stand above the walkers on the
        # Gate side of the Helipad pass. Check both passes, including the
        # corners and the edges of the paths. Within three horizontal units
        # (roughly melee range) there should be at most one step in height.
        for west, east in ((384, 440), (584, 632)):
            for y in range(476, 530):
                for x in range(west-3, east):
                    heights = [cell[1] for row in site.cells[y:y+4] for cell in row[x:x+4]]
                    self.assertLessEqual(max(heights)-min(heights), 1, (x, y))

    def test_both_roads_reachable_from_each_hollow(self):
        site = cp.Site()
        site.build()
        points, edges = site.routes()
        # The route graph starts at A and checks clearance along every step.
        # Stay inside each hollow so a detour around the outside of the
        # embankments cannot make a sealed end appear accessible.
        for name, west, east in [('B–A', 392, 432), ('A–C', 592, 624)]:
            with self.subTest(hollow=name):
                center = min(range(len(points)), key=lambda i:
                             (points[i][0] - (west+east)//2)**2 + (points[i][1] - 504)**2)
                x, y, _ = points[center]
                self.assertTrue(west < x < east and 481 <= y < 528, (x, y))
                seen = {center}
                pending = [center]
                while pending:
                    for neighbor in edges[pending.pop()]:
                        x, y, _ = points[neighbor]
                        if neighbor not in seen and west < x < east and 468 <= y <= 540:
                            seen.add(neighbor)
                            pending.append(neighbor)
                rows = {points[i][1] for i in seen}
                self.assertIn(468, rows, 'no walkable route to the northern dirt track')
                self.assertIn(540, rows, 'no walkable route to the southern highway')


if __name__ == '__main__':
    main()
