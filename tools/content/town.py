"""Seeded districts shared by the Blackwood client and match server."""
from collections import defaultdict
from functools import lru_cache
from random import Random
from struct import pack

from . import checkpoint as cp
from .town_architecture import Architecture
from .town_buildings import plan
from .town_districts import Districts
from .town_layout import ORDERS, Placement, connect, order
from .town_streets import TownSite

DENSITIES = ('open', 'mixed', 'dense')
SEEDS = (173, 421, 934, 92356)
DEFAULT = (SEEDS[0], 'dense')
WEST, NORTH, EAST, SOUTH = 59, 57, 371, 357


def variants():
    for seed in SEEDS:
        for density in DENSITIES:
            if (seed,density) != DEFAULT:
                yield seed, density, f'town-{seed}-{density}.bin'


def inside(x, y):
    return WEST <= x < EAST and NORTH <= y < SOUTH


def network(site, town):
    """Extend the street grid across each usable level and flood from Gate A."""
    grid, edges, safe = site.street_grid()
    # Index the entire Apex footprint. At integer probe positions a radius
    # of 1.7 intersects a hull up to one additional grid unit on each side.
    footprints = defaultdict(list)
    affected = set()
    for box in town.hulls:
        a, b, c, d = box[:4]
        # A six-unit edge can meet this hull even if neither endpoint
        # does. Include all possible starting nodes within sweep range.
        for x in range(a-7+(9-a)%6,c+8,6):
            for y in range(b-7+(7-b)%6,d+8,6):
                affected.add((x,y))
        for x in range(a-1,c+2):
            for y in range(b-1,d+2):
                footprints[x,y].append(box)

    @lru_cache(None)
    def levels(x, y):
        nearby = footprints.get((x,y), ())
        result = []
        for z in sorted({0, *(h for *_,h,deck in nearby if deck)}):
            if not z and not safe(x,y):
                continue
            if any(lo < z+9.5 and hi > z for _,_,_,_,lo,hi,_ in nearby):
                continue
            if z>2 and not all(any(a<=u<=c and b<=v<=d and deck and z-2<=hi<=z
                                   for a,b,c,d,_,hi,deck in nearby)
                               for u in (x-1.7,x+1.7) for v in (y-1.7,y+1.7)):
                continue
            result.append(z)
        return result

    # Keep existing street edges away from hulls. Probe both ways
    # at unit intervals on the stairs, including the intervening headroom.
    streets = dict(zip(grid,edges))
    points = [cp.EXITS[0]]
    index = {points[0]: 0}
    graph = []
    for x,y,z in points:
        adjacent = []
        if not z and (x,y) not in affected and (x,y) in streets:
            adjacent = [(*grid[i],0) for i in streets[x,y]]
        else:
            for dx,dy in ((0,1),(0,-1),(1,0),(-1,0)):
                h = z
                for j in range(1,7):
                    u,v = x+j*dx,y+j*dy
                    h = next((s for s in levels(u,v) if abs(s-h)<=1),None)
                    if h is None:
                        break
                else:
                    adjacent.append((u,v,h))
        row = []
        for p in adjacent:
            if p not in index:
                index[p] = len(points)
                points.append(p)
            row.append(index[p])
        graph.append(row)
    for p in town.anchors:
        if p not in index:
            raise ValueError(f'Unreachable Blackwood room or landing at {p}')
    for plan in town.plans:
        town.place(*plan['origin'],plan['turns'])
        d = plan['gap']
        for p in [(3,3,0),(3,3,12),(d+15,3,12),
                  *[(-d-15,3,z*12) for z in range(plan['floors'])]]:
            if town.point(*p) not in index:
                raise ValueError(f"Disconnected {plan['name']} at {p}")
    return [(x,y,z+2) for x,y,z in points],graph


def road(site, x, y, length, vertical):
    def stripe(side, along, w, size, material):
        if vertical:
            site.rect(x+side,y+along,w,size,material,ceiling=48)
        else:
            site.rect(x+along,y+side,size,w,material,ceiling=48)
    stripe(-14,0,28,length,cp.CONCRETE)
    stripe(-10,0,20,length,cp.ROAD)
    for side in (-10,9):
        stripe(side,0,1,length,cp.WHITE)
    for j in range(0,length-5,12):
        stripe(0,j,1,5,cp.YELLOW)


def check_approaches(points, graph):
    """Trace opposing flanks beyond the last row of extraction cover."""
    def reaches(start,axis,sign):
        center = points[start]
        queue,seen = [start],{start}
        for i in queue:
            for j in graph[i]:
                if j in seen or points[j][2]!=2:
                    continue
                seen.add(j)
                delta = (points[j][axis]-center[axis])*sign
                # Except at the boarding point the two routes must stay in
                # opposite half-planes. Two doors onto one lane do not count.
                if delta<=0 or abs(points[j][1-axis]-center[1-axis])>36:
                    continue
                if delta>=36:
                    return True
                queue.append(j)
        return False

    for x,y,_ in cp.EXITS:
        start = points.index((x,y,2))
        if not any(all(reaches(start,axis,sign) for sign in (-1,1)) for axis in (0,1)):
            raise ValueError(f'Single approach to extraction at {(x,y)}')


def generate(seed, density):
    rng = Random(seed)
    count = DENSITIES.index(density)+1
    site = TownSite(seed)
    site.build()
    # The game indexes rolls and mission caches backwards from the last item.
    # Keep that suffix intact, including the existing gun/ammo probabilities.
    loot_count = sum(1 for _ in cp.candidates()) + len(cp.CACHE_OFFSETS)*len(cp.CACHE_LOAD)
    loot = site.entities[-loot_count:]
    site.entities = [e for e in site.entities[:-loot_count]
                     if not inside(*cp.ENTITY.unpack(e)[:2]) or cp.ENTITY.unpack(e)[4]==2]
    site.blocked = {p for p in site.blocked if not inside(*p)}
    site.trees = [p for p in site.trees if not inside(*p)]
    site.buildings = [b for b in site.buildings if not inside(*b[:2])]
    site.rect(WEST,NORTH,EAST-WEST,SOUTH-NORTH,cp.MOSS,ceiling=48)
    town = Architecture(site)

    # Draw the street plan before choosing how many lots to fill. Matched
    # densities share the streets, first staircase and survivor spawn.
    x1, y1 = rng.choice((161,167,173)), rng.choice((201,207))
    x2, y2 = rng.choice((281,287,293)), rng.choice((129,135,141))
    x3, y3 = rng.choice((275,281)), rng.choice((285,291))
    plans = [(x1,y1,0,rng.choice((12,18)),'clinic'),
             (x2,y2,rng.choice((1,3)),rng.choice((12,18)),'market'),
             (x3,y3,rng.choice((0,2)),rng.choice((12,18)),'depot')]
    # The depot and its return stair must fit inside the district, with
    # clearance on both sides when the district changes corners.
    if plans[2][3]==18:
        plans[2] = (x3,y3,0 if x3==281 else 2,18,'depot')
    # The east stair spans 24 by 12. Keep the six-unit approaches and
    # two-unit body clearance around the Rogue pad free on every seed.
    _,_,turns,gap,name = plans[1]
    if turns==1 and any(abs(x-(x2+30))<=20 and abs(y-(y2+gap+18))<=14
                        for x,y,_ in cp.ROGUE_STARTS):
        plans[1] = (x2,y2,3,gap,name)
    split = rng.choice((231,237))
    road(site,split,NORTH,SOUTH-NORTH,True)
    road(site,WEST,y2,EAST-WEST,False)
    road(site,x1,NORTH,SOUTH-NORTH,True)
    road(site,x3,split+12,SOUTH-split-12,True)
    road(site,WEST,split+12,EAST-WEST,False)
    # A through street or a T junction changes access to the east lots.
    if rng.randrange(2):
        road(site,347,NORTH,SOUTH-NORTH,True)
    if rng.randrange(2):
        road(site,WEST,333,EAST-WEST,False)
    # Join the new block grid to the existing eastbound streets and the
    # southern arterial. Keep the turn bays outside the buildable lots.
    for y,exit_y,width in ((y2,167,10),(split+12,274,12)):
        site.rect(354,y-9,14,exit_y-y+9,cp.ROAD,ceiling=48)
        site.rect(354,exit_y-width//2,17,width,cp.ROAD,ceiling=48)
    site.rect(x3-9,336,329-x3,16,cp.ROAD,ceiling=48)
    site.rect(312,336,16,21,cp.ROAD,ceiling=48)
    site.rect(150,345,x1-140,12,cp.DIRT,ceiling=48)
    for x,y in ((x1,y2),(x1,split+12),(x3,split+12)):
        site.rect(x-10,y-10,20,20,cp.ROAD,ceiling=48)
        for a in range(-8,9,4):
            site.rect(x+a,y+11,2,4,cp.WHITE,ceiling=48)
    # Architecture uses independent streams. Adding a denser lot must never
    # redraw the apartment someone just learned on a more open layout.
    for i,(x,y,turns,d,kind) in enumerate(plans[:count]):
        lots = Random(f'{seed}/{kind}')
        width = 54 if kind=='clinic' else 48
        if kind=='depot':
            available = (x-215 if turns==0 else 341-x)-d
            width = lots.choice([w for w in (48,54,60) if w<=available])
        max_garage = (227-x if i==0 else 207-y if i==1 else 341-x if turns==0 else x-215)-d
        garage = lots.choice([w for w in (36,42,48) if w<=max_garage])
        building = plan(lots,kind,width)
        town.place(x,y,turns)
        for left,right,front in ((-d-width,-d,-34),(d,d+garage,-46)):
            a,b,c,e = town.bounds(left,front,right,24)
            site.rect(a,b,c-a,e-b,cp.CONCRETE,ceiling=48)
        town.pair(x,y,turns,d,building,garage)

    homes = Random(f'{seed}/homes')
    stories = homes.choice((2,3))
    first = homes.choice((48,54,60))
    second = homes.choice([w for w in (48,54,60) if w!=first])
    # Swap complete plans between the two residential lots independently
    # of the room draws, keeping each entrance oriented toward the road.
    residential = [(125,111,2),(65,261,0)]
    if seed%2==0:
        residential.reverse()
    for x,y,turns,kind,width,depth,height in [
        (*residential[0],'apartments',first,homes.choice((48,54)),stories),
        (*residential[1],'apartments',second,homes.choice((48,54)),5-stories),
        (161,267,0,'office',48,homes.choice((48,54)),homes.choice((2,3))),
        (221,111,2,'shopflat',48,48,2),
    ][:2*count]:
        town.place(x,y,turns)
        a,b,c,e = town.bounds(16,-9,32,0)
        site.rect(a,b,c-a,e-b,cp.CONCRETE,ceiling=48)
        extension = 24 if kind=='apartments' and turns==0 else 0
        plan(homes,kind,width,depth,height,extension=extension).emit(town)
    if count==3:
        site.building(143,66,24,30,cp.SIDING,'shop','FRUIT')
        site.building(146,270,24,36,cp.BRICK,'house',clearance=10)
    for i in range(count,3):
        x,y = plans[i][:2]
        for sign in (-1,1):
            if i==1:
                site.building(x,y+sign*41-16,36,32,cp.BRICK,'shop','MARKET')
            else:
                site.building(x+sign*39,y-16,36,32,cp.BLOCK,'depot','DEPOT')
    # Smaller lots narrow the long sightlines between the linked buildings.
    for x,y in [(60,164),(60,202),(263,211),(315,211)][:2*(count-1)]:
        site.cabin(x,y,cp.BLOCK if x<100 else cp.BRICK)
        site.buildings.append((x,y,24,24,'cabin'))
    for x,y in ((x1-12,y2-11),(x1+12,y2-11),(x3-12,split+23),(x3+12,split+23),
                (split-12,y2-12),(split+12,y2-12),(split-12,split+24)):
        town.streetlight(x,y)
    for x,y in [(68,120),(119,118),(218,115),(216,315),
                (118,328),(215,328),(269,336),(334,339),(359,217),
                (239,186),(243,120),(240,76),(354,73),(82,252)]:
        site.tree(x,y,117)
    for x, y in ((x1-6,y1-28),(x1+6,y1-28),(x3,split+16)):
        site.light(x,y,12,23,(78,68,51))

    town.place(x1,y1,0)
    d = plans[0][3]
    # Leave the west pistol in place. Move the other rolls into the halls
    # and retain the School's west-side rifle near its original approach.
    drops = [(104,158,0),(104,164,0),(x1+4,151,0),(x1+4,155,0),
             town.point(-d-15,3),town.point(-d-21,3),
             town.point(d+15,-3),town.point(d+21,-3),
             town.point(-d-15,3,24),town.point(d+15,3,12),town.point(-d-15,3,12),
             (350,192,0),(350,198,0),(350,222,0),(356,232,0)]
    # Two of the district's existing rolls reward searching upstairs.
    for slot,home in zip((12,13), (p for p in town.structures if p['name']=='APARTMENTS')):
        town.place(*home['origin'],home['turns'])
        drops[slot] = town.point(27,27,(home['floors']-1)*12)
    mapping = Districts(town,seed,count).build()
    cedar = dict.fromkeys((x,y) for x,y,*_ in map(cp.ENTITY.unpack,loot) if inside(x,y))
    mapping.update(zip(cedar,drops,strict=True))
    pickups = set()
    for raw in loot:
        x,y,z,_,*attrs = cp.ENTITY.unpack(raw)
        if (x,y) in mapping:
            x,y,h = mapping[x,y]
            # The simulation reads entity z. The renderer and touch pickup
            # use the terrain-relative height in tenths stored in attr1.
            z = h+1
            raw = cp.ENTITY.pack(x,y,z,h*10,*attrs)
        pickups.add((x,y,z-1))
        site.entities.append(raw)
    layout = Placement(order(seed))
    layout.install(site,town)
    connect(site)
    pickups = {layout.point(*p) for p in pickups}
    points, graph = network(site,town)
    check_approaches(points,graph)
    ground = {p[:2] for p,row in zip(points,graph) if p[2]==2 and len(row)==4}
    for x,y,_ in site.rogues:
        if (x,y) not in ground:
            raise ValueError(f'Obstructed Rogue start at {(x,y)}')
    positions = set(points)
    for p in [*cp.EXITS,*cp.HUBS,*cp.TERMINALS,*site.walks,*pickups,
              *(p for group in site.squads for p in group)]:
        x,y,h = p
        if not any((u,v,h+2) in positions and (x-u)**2+(y-v)**2<=36
                   for u in range(x-6+(2-x)%6,x+7,6) for v in range(y-6+(-y)%6,y+7,6)):
            raise ValueError(f'Unreachable town pickup or start at {p}')
    return site,town,points,graph


def stats(site):
    """Count street footprints once, excluding bridge decks and open setbacks."""
    buildings = [b for b in site.buildings if b[4]!='bridge']
    area = 0
    for b in buildings:
        if b in site.outlines:
            poly,_ = site.outlines[b]
            area += abs(sum(x*v-y*u for (x,y),(u,v) in zip(poly,poly[1:]+poly[:1])))//2
        else:
            area += b[2]*b[3]
    return len(buildings), area/(cp.SIZE*cp.SIZE)


def files(seed,density):
    from .pack import route_bytes
    site,town,points,graph = generate(seed,density)
    return (site.encode(),route_bytes(points,graph),town.mesh(),site.overview().encode()), *stats(site)


def bundle(seed,density):
    parts, count, coverage = files(seed,density)
    # Append the start-table index, keeping all existing section offsets.
    header = pack('<6I', *(len(part) for part in parts), count, round(coverage*1000))
    return header + b''.join(parts) + bytes([ORDERS.index(order(seed))])
