"""The regular Blackwood player and match server use the same generated district."""
from pathlib import Path
from random import Random
from struct import unpack_from
from tempfile import TemporaryDirectory
from unittest import TestCase

from tools.content import checkpoint as cp, pack, town
from tools.content.town_buildings import plan


class Blackwood(TestCase):
    def test_market_stairs_leave_rogue_pad_open(self):
        _,_,points,edges = town.generate(8,'dense')
        self.assertEqual(len(edges[points.index((326,156,2))]),4)

    def test_recessed_dispatch_room(self):
        # This seed puts the radio desk in a narrower rear wing.
        _,blocks,points,_ = town.generate(0,'dense')
        office = next(b for b in blocks.structures if b['name']=='DISPATCH')
        blocks.place(*office['origin'],office['turns'])
        self.assertEqual(office['rear'],48)
        self.assertIn(blocks.point(33,39,14),points)

    def test_default_player_matches_online(self):
        with TemporaryDirectory() as tmp:
            client, server = Path(tmp)/'client', Path(tmp)/'server'
            overview = client/'blackwood.svg'
            pack.blackwood(client,overview)
            pack.blackwood(server)
            for path in ['checkpoint.routes','packages/maps/blackwood_checkpoint.cgz']:
                self.assertEqual((client/path).read_bytes(),(server/path).read_bytes())
            self.assertTrue((client/'town.mesh').stat().st_size)
            self.assertFalse((server/'town.mesh').exists())
            routes = (server/'checkpoint.routes').read_bytes()
            levels = {unpack_from('<3f',routes,8+i*12)[2] for i in range(unpack_from('<I',routes)[0])}
            self.assertTrue({2,14,26} <= levels)
            self.assertIn('Cedar Heights',overview.read_text())

    def test_matched_density(self):
        layouts = []
        apartments = None
        for i,density in enumerate(town.DENSITIES,1):
            site,blocks,points,edges = town.generate(173,density)
            cedar = [p for p in blocks.plans if town.inside(*p['origin'])]
            self.assertEqual(len(cedar),i)
            self.assertEqual(cedar[:-1],layouts)
            layouts = cedar
            self.assertEqual(len(blocks.plans),i+1)
            self.assertEqual(blocks.plans[-1]['name'],'DISPATCH')
            self.assertEqual(town.stats(site)[0],(54,69,86)[i-1])
            self.assertTrue({'HAYLOFT','DISPATCH','FARMHOUSE','SCHOOL','HOSPITAL','DINER'}
                            <= {b['name'] for b in blocks.structures})
            halls = {b['name'] for b in blocks.aisles}
            self.assertTrue({'packing','milking','sawmill','gym','freight','inspection','boxcar','hangar'} <= halls)
            self.assertEqual('triage' in halls,i>=2)
            self.assertEqual('arcade' in halls,i>=2)
            self.assertEqual(sum(p['name']=='boxcar' for p in blocks.aisles),2)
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
            homes = [b for b in blocks.structures if b['name']=='APARTMENTS']
            self.assertEqual(len(homes),2)
            self.assertEqual({b['floors'] for b in homes},{2,3})
            self.assertNotEqual(homes[0]['width'],homes[1]['width'])
            if apartments is not None:
                self.assertEqual(homes,apartments)
            apartments = homes
            self.check_doors_and_floors(blocks,points)
            if density=='dense':
                count,coverage = town.stats(site)
                label = f'{count} buildings · {round(coverage*1000)/10}% land coverage'
                script = Path(__file__).resolve().parents[2]/'apps/player/town.js'
                self.assertIn(label,script.read_text())
                self.assertTrue(any(b['rear']<b['width'] for b in blocks.structures))
                self.assertTrue({'OFFICE','SHOPFLAT','DEPOT','MARKET','CLINIC'} <=
                                {b['name'] for b in blocks.structures})
            mesh = blocks.mesh()
            batches,vertices = unpack_from('<II',mesh)
            self.assertEqual(len(mesh),8+24*(batches+vertices))
            self.assertLessEqual(batches,4096)
            self.assertLessEqual(vertices,500000)
            for j in range(batches):
                tex,start,count = unpack_from('<III',mesh,8+24*j)
                self.assertTrue(0<tex<len(cp.TEXTURES))
                self.assertEqual(count%4,0)
                self.assertLessEqual(count,8192)
                self.assertLessEqual(start+count,vertices)
            # A point on the street below must never collect a deck pickup.
            cache = len(cp.CACHE_LOAD)*len(cp.CACHE_OFFSETS)
            rolls = list(cp.candidates())
            loot = site.entities[-cache-len(rolls):-cache]
            levels = set()
            upstairs = set()
            for raw,(_,item,_) in zip(loot,rolls,strict=True):
                x,y,z,elevation,kind,tag,*_ = cp.ENTITY.unpack(raw)
                self.assertEqual((kind,tag),cp.SHOTGUN if item==cp.SHOTGUN else (item,0))
                if town.inside(x,y):
                    self.assertEqual(elevation,(z-1)*10)
                    levels.add(z-1)
                elif z>1:
                    self.assertEqual((z,elevation),(13,120))
                    self.assertIn((x,y,14),points)
                    upstairs.add((x,y))
            self.assertEqual(levels,{0,12,24})
            self.assertEqual(len(upstairs),8)
            self.assertEqual([cp.ENTITY.unpack(raw)[:3] for raw in site.entities[-cache:]],
                             [(x+dx,y+dy,1) for (x,y,_),offsets in
                              zip(cp.HUBS+cp.EXITS,cp.CACHE_OFFSETS,strict=True) for dx,dy in offsets])

    def check_doors_and_floors(self,blocks,points):
        reachable = set(points)
        for b in blocks.structures:
            blocks.place(*b['origin'],b['turns'])
            def blocked(x,y,z):
                i,j,h = blocks.point(x,y,z+4)
                return any(l<i<r and t<j<d and low<h<high
                           for l,t,r,d,low,high,_ in blocks.hulls)
            for i in range(b['floors']):
                z = 12*i
                self.assertEqual(blocked(24,1,z),i!=0)
                self.assertEqual(blocked(b['width']-1,24,z),not (b['linked'] and i==1))
                self.assertTrue(blocked(24,b['depth']-1,z))
                self.assertIn(blocks.point(21,39,z+2),reachable)
            self.assertNotIn(blocks.point(21,39,b['floors']*12+2),reachable)
            if b['name']=='DEPOT':
                self.assertNotIn(blocks.point(33,9,14),reachable)
                self.assertIn(blocks.point(33,21,14),reachable)

    def test_floor_plans(self):
        homes = [plan(Random(s),'apartments',60,54,3) for s in range(16)]
        self.assertGreater(len(set(h.levels for h in homes)),1)
        self.assertEqual({h.rear for h in homes},{48,60})
        for home in homes:
            self.assertEqual(len(home.levels),3)
            self.assertNotIn('bedroom',(home.levels[0].front,home.levels[0].rear))
            for level in home.levels[1:]:
                self.assertIn('bedroom',(level.front,level.rear))
                self.assertIn('front' if level.front=='bedroom' else 'rear',level.enclosed)
        self.assertEqual(plan(Random(0),'clinic',54).levels[1].front,'ward')
        self.assertEqual(plan(Random(0),'depot',54).levels[1].front,'void')

    def test_seed_regeneration(self):
        first, count, coverage = town.files(421,'mixed')
        self.assertEqual((count,round(coverage,3)),(69,.113))
        self.assertEqual(first,town.files(421,'mixed')[0])
        other, _, _ = town.files(934,'mixed')
        # The northern landing moves from the second to the third floor
        # between two choices in the regular CPU menu.
        def north_landing(parts):
            routes = parts[1]
            return {z for x,y,z in (unpack_from('<3f',routes,8+12*i)
                                    for i in range(unpack_from('<I',routes)[0]))
                    if (x,y)==(104,72)}
        self.assertEqual(north_landing(first),{2,14})
        self.assertEqual(north_landing(other),{2,14,26})
        for original,changed in zip(first,other,strict=True):
            self.assertNotEqual(original,changed)
