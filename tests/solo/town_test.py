"""Generated Solo districts share the map, item-roll and layered navigation formats."""
from struct import unpack_from
from unittest import TestCase

from tools.content import checkpoint as cp, town


class CedarHeights(TestCase):
    def test_matched_density(self):
        layouts = []
        for i,density in enumerate(town.DENSITIES,1):
            site,blocks,points,edges = town.generate(173,density)
            self.assertEqual(len(blocks.plans),i)
            self.assertEqual(blocks.plans[:-1],layouts)
            layouts = blocks.plans
            self.assertEqual(len(points),len(set(points)))
            self.assertTrue(all(a in edges[b] for a,row in enumerate(edges) for b in row))
            self.assertTrue(all(p in points for p in [(x,y,2) for x,y,_ in cp.EXITS]))
            for plan in layouts:
                x,y = plan['origin']
                self.assertEqual(site.cells[y][x][1],0)
                for z in (2,14):
                    self.assertTrue(any(abs(a-x)==abs(b-y)==3 and c==z for a,b,c in points))
            buildings = [b for b in site.buildings if town.inside(*b[:2]) and b[4]!='bridge']
            self.assertEqual(len(buildings),4+4*i)
            mesh = blocks.mesh()
            batches,vertices = unpack_from('<II',mesh)
            self.assertEqual(len(mesh),8+24*(batches+vertices))
            for j in range(batches):
                tex,start,count = unpack_from('<III',mesh,8+24*j)
                self.assertTrue(0<tex<len(cp.TEXTURES))
                self.assertEqual(count%4,0)
                self.assertLessEqual(start+count,vertices)
            # A point on the street below must never collect a deck pickup.
            cache = len(cp.CACHE_LOAD)*len(cp.CACHE_OFFSETS)
            rolls = list(cp.candidates())
            loot = site.entities[-cache-len(rolls):-cache]
            levels = set()
            for raw,(_,item,_) in zip(loot,rolls,strict=True):
                x,y,z,elevation,kind,tag,*_ = cp.ENTITY.unpack(raw)
                self.assertEqual((kind,tag),cp.SHOTGUN if item==cp.SHOTGUN else (item,0))
                if town.inside(x,y):
                    self.assertEqual(elevation,(z-1)*10)
                    levels.add(z-1)
            self.assertEqual(levels,{0,12,24})

    def test_seed_regeneration(self):
        first, count, coverage = town.files(421,'mixed')
        self.assertEqual((count,round(coverage,3)),(12,.136))
        self.assertEqual(first,town.files(421,'mixed')[0])
        other, _, _ = town.files(934,'mixed')
        for original,changed in zip(first,other,strict=True):
            self.assertNotEqual(original,changed)
