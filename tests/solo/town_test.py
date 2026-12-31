"""The regular Blackwood player and match server use the same generated district."""
from itertools import combinations
from math import dist
from pathlib import Path
from random import Random
from struct import unpack_from
from tempfile import TemporaryDirectory
from unittest import TestCase
from unittest.mock import patch

from tools.content import checkpoint as cp, pack, town
from tools.content.town_buildings import plan
from tools.content.town_layout import CENTERS, ORDERS, Placement, order, sector
from tools.content.town_streets import TownSite


class Blackwood(TestCase):
    def test_complete_district_moves(self):
        self.assertEqual(len(ORDERS),24)
        for positions in ORDERS:
            layout = Placement(positions)
            squads,rogues,walks,yaws = layout.starts()
            self.assertEqual(len({p for row in squads for p in row}),16)
            self.assertEqual(len(rogues),32)
            self.assertGreater(min(dist(a,b) for a,b in combinations(rogues,2)),120)
            self.assertGreater(min(dist(a,b) for a in rogues for b in cp.EXITS),100)
            for i,corner in enumerate(positions):
                self.assertEqual(layout.point(*CENTERS[i]),CENTERS[corner])
                self.assertTrue(all(sector(x,y)==corner for x,y,_ in squads[i]))
                self.assertEqual(walks[3+i],squads[i][0])
                self.assertEqual(yaws[i],(cp.SQUADS[i][2]+90*layout.turns[i])%360)
            for p in cp.EXITS+cp.TERMINALS+cp.HUBS:
                self.assertEqual(layout.point(*p),p)
        for i in range(4):
            self.assertEqual({order(s)[i] for s in town.SEEDS},set(range(4)))
            # Moving the entire map rigidly would keep the same diagonal rival.
            self.assertGreater(len({order(s).index(3-order(s)[i]) for s in town.SEEDS}),1)

    def test_sector_boundaries(self):
        with self.assertRaisesRegex(ValueError,'District boundary'):
            Placement(order(421)).bounds(661,851,685,853)

    def test_bundle_selects_native_starts(self):
        parts = (b'map',b'routes',b'mesh',b'<svg/>')
        with patch.object(town,'files',return_value=(parts,98,.156)):
            for seed in town.SEEDS:
                data = town.bundle(seed,'dense')
                sizes = unpack_from('<4I',data)
                self.assertEqual(sizes,tuple(map(len,parts)))
                self.assertEqual(data[24:-1],b''.join(parts))
                self.assertEqual(ORDERS[data[24+sum(sizes)]],order(seed))
        self.assertEqual(order(town.DEFAULT[0]),ORDERS[0])

    def test_rotated_positions_and_colliders(self):
        layout = Placement(order(421))
        entity = cp.ENTITY.pack(144,144,5,1480,2,100,0,0,0,0,0)
        squad = cp.ENTITY.unpack(layout.entity(entity))
        self.assertEqual(squad[:4],(878,142,5,2380))
        clip = cp.ENTITY.pack(144,144,0,120,15,10,20,5,0,0,0)
        self.assertEqual(cp.ENTITY.unpack(layout.entity(clip))[:8],(878,142,0,120,15,20,10,5))
        self.assertEqual(layout.bounds(142,140,146,148),(874,140,882,144))

    def test_single_exit_lane_is_rejected(self):
        points = [(512,456+i,2) for i in range(0,37,6)]
        with self.assertRaisesRegex(ValueError,'Single approach'):
            town.check_approaches(points,[[i+1] for i in range(6)]+[[]])

    def test_street_variants(self):
        def streets(seed):
            site = TownSite(seed)
            site.roads()
            self.assertIn(((512,80),(512,944)),site.streets)
            return tuple(site.streets)
        self.assertEqual(streets(173),streets(173))
        self.assertEqual(len({streets(s) for s in town.SEEDS}),len(town.SEEDS))

    def test_open_sky_above_roads(self):
        site = TownSite(173)
        site.rect(10,10,12,12,cp.ROAD,ceiling=48)
        site.rect(20,10,12,12,cp.CONCRETE)
        self.assertEqual(site.cells[15][20][7],cp.SKY)
        site.rect(20,10,12,12,cp.CONCRETE,ceiling=10,roof=cp.TIN)
        self.assertEqual(site.cells[15][20][7],cp.CONCRETE)

    def test_market_stairs_leave_rogue_pad_open(self):
        site,_,points,edges = town.generate(8,'dense')
        for x,y,_ in site.rogues:
            self.assertEqual(len(edges[points.index((x,y,2))]),4)
        self.assertIn(Placement(order(8)).point(326,156,2),points)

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
            self.assertEqual(town.stats(site)[0],(61,80,98)[i-1])
            self.assertTrue({'relay','trailhead'} <= {b[4] for b in site.buildings})
            self.assertIn((374,114,2),points)
            self.assertIn((626,954,2),points)
            if i==1:
                streets,crossings = site.streets,blocks.crossings
            self.assertEqual((streets,crossings),(site.streets,blocks.crossings))
            self.assertEqual(len(crossings),4)
            self.assertGreater(len({kind for _,_,kind in crossings}),1)
            self.assertEqual(sum(p['name']=='TOWNHOUSE' for p in blocks.structures),4)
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
            # Only the lots that travel with Cedar count toward its density.
            buildings = [b for b in site.buildings
                         if sector(b[0]+b[2]//2,b[1]+b[3]//2)==0 and b[4]!='bridge']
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
            self.assertEqual(len(upstairs),12)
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
                if b.get('wings'):
                    self.assertFalse(blocked(24,b['depth']-1,z))
                    if b['name']=='HOSPITAL':
                        self.assertEqual(blocked(39,b['depth']-1,z),i!=1)
                        self.assertIn(blocks.point(39,b['depth']+(3 if i else 33),z+2),reachable)
                    for left,right,door,out in b['wings']:
                        self.assertEqual(blocked(out+6,b['depth']+b['extension']-1,z),i!=0)
                elif b.get('service'):
                    x,y = b['service']
                    if not i or b['name']!='DINER':
                        self.assertEqual(blocked(x,y-1,z),i!=0)
                    if b['name']=='DINER' and i:
                        self.assertTrue(blocked(x,47,z))
                else:
                    self.assertTrue(blocked(24,b['depth']-1,z))
                check = 15 if b['name']=='TOWNHOUSE' else 39
                self.assertIn(blocks.point(21,check,z+2),reachable)
            self.assertNotIn(blocks.point(21,check,b['floors']*12+2),reachable)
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
        self.assertEqual((count,round(coverage,3)),(80,.134))
        self.assertEqual(first,town.files(421,'mixed')[0])
        other, _, _ = town.files(934,'mixed')
        # The northern landing moves from the second to the third floor
        # between two choices in the regular CPU menu.
        def north_landing(parts,seed):
            routes = parts[1]
            landing = Placement(order(seed)).point(104,72)
            return {z for x,y,z in (unpack_from('<3f',routes,8+12*i)
                                    for i in range(unpack_from('<I',routes)[0]))
                    if (x,y)==landing}
        self.assertEqual(north_landing(first,421),{2,14})
        self.assertEqual(north_landing(other,934),{2,14,26})
        for original,changed in zip(first,other,strict=True):
            self.assertNotEqual(original,changed)
