"""Place whole starting districts around Blackwood's fixed civic spine."""
from itertools import permutations
from random import Random

from . import checkpoint as cp
from .town_architecture import VERTEX

# All four centers lie on the six-unit routing lattice. Each district has
# two inward-facing sides connecting to the surrounding streets.
CENTERS = ((200,198),(824,198),(200,822),(824,822))
RADIUS = 144
ORIENTATIONS = (0,1,3,2)
ORDERS = tuple(permutations(range(4)))
# Each starting area visits each corner once in the four packaged towns.
FEATURED = {173:(0,1,2,3), 421:(1,0,3,2), 934:(2,3,1,0), 92356:(3,2,0,1)}

# When a district changes neighbors, keep the independent starts more than
# 120 units apart. These coordinates are on the new district's own streets,
# before rotation. The northeastern seam also needs an alternate for the
# street pad that would otherwise look straight into the Cedar depot wall.
ALTERNATE_PADS = {
    (0,1): {(326,156):(260,138), (758,342):(278,270)},
    (0,3): {(326,156):(260,138)},
    (2,3): {(164,750):(164,762)},
    (3,0): {(746,750):(782,762)},
    (3,1): {(746,750):(782,822)},
    (3,2): {(746,750):(776,774)},
}


def order(seed):
    return FEATURED.get(seed) or Random(f'{seed}/districts').choice(ORDERS)


def sector(x,y):
    i = int(x>=512) + 2*int(y>=512)
    u,v = CENTERS[i]
    return i if abs(x-u)<RADIUS and abs(y-v)<RADIUS else None


def connect(site):
    """Grade the two inward edges of every lot into continuous footpaths.

    A newly adjacent hillside can close a door on the other side of the lot
    line. Only grade natural ground, leaving paint, paving and props intact.
    """
    def path(x,y,w,h):
        for j in range(y,y+h):
            row = site.cells[j]
            for i in range(x,x+w):
                c = row[i]
                if c[0] and c[4] in (cp.GRASS,cp.MOSS,cp.STUBBLE) and c[5]==cp.SKY:
                    row[i] = bytes((4,0,c[2],cp.DIRT,cp.DIRT,cp.SKY,0,cp.SKY,0))

    for x,y in CENTERS:
        east = x+RADIUS if x<512 else x-RADIUS
        south = y+RADIUS if y<512 else y-RADIUS
        path(east-5,y-RADIUS,10,2*RADIUS)
        path(x-RADIUS,south-5,2*RADIUS,10)


class Placement:
    def __init__(self, destinations):
        self.destinations = destinations
        self.turns = tuple((ORIENTATIONS[j]-ORIENTATIONS[i])%4 for i,j in enumerate(destinations))

    def xy(self, i, x, y):
        if i is None or not self.turns[i]:
            return x,y
        a,b = CENTERS[i]
        x,y = x-a,y-b
        for _ in range(self.turns[i]):
            x,y = -y,x
        u,v = CENTERS[self.destinations[i]]
        return x+u,y+v

    def point(self, x, y, *rest):
        return (*self.xy(sector(x,y),x,y),*rest)

    def bounds(self,x,y,r,b):
        i = sector((x+r)/2,(y+b)/2)
        # Never slice a solid or a building in two to fit a layout.
        if any(sector(u,v)!=i for u in (x+.25,r-.25) for v in (y+.25,b-.25)):
            raise ValueError(f'District boundary crosses {(x,y,r,b)}')
        x,y = self.xy(i,x,y)
        r,b = self.xy(i,r,b)
        return min(x,r),min(y,b),max(x,r),max(y,b)

    def entity(self, raw):
        record = list(cp.ENTITY.unpack(raw))
        x,y,_,_,kind = record[:5]
        i = sector(x,y)
        if i is None or not self.turns[i]:
            return raw
        record[:2] = self.xy(i,x,y)
        if kind in (2,10):  # Native player start or oriented model
            record[3] = (record[3]+900*self.turns[i])%3600
        elif kind==15 and self.turns[i]%2:  # CLIP half-extents
            record[5],record[6] = record[6],record[5]
        return cp.ENTITY.pack(*record)

    def starts(self):
        pads = {}
        for move in enumerate(self.destinations):
            pads.update(ALTERNATE_PADS.get(move,{}))
        return ([[self.point(*p) for p in group] for group in cp.STARTS],
                [self.point(*pads.get((x,y),(x,y)),z) for x,y,z in cp.ROGUE_STARTS],
                [self.point(*p) for p in cp.WALKS],
                [(yaw+90*t)%360 for (_,_,yaw),t in zip(cp.SQUADS,self.turns)])

    def install(self, site, a):
        site.districts = self.destinations
        site.squads,site.rogues,site.walks,site.yaws = self.starts()
        footprints = []
        outlines = {}
        for old in site.buildings:
            x,y,w,h,use = old
            l,t,r,b = self.bounds(x,y,x+w,y+h)
            new = (l,t,r-l,b-t,use)
            footprints.append(new)
            i = sector(x+w/2,y+h/2)
            if old in site.outlines:
                shape,doors = site.outlines[old]
                outlines[new] = ([self.xy(i,*p) for p in shape],
                                 [(self.xy(i,*p),self.xy(i,*q)) for p,q in doors])
            elif i is not None and self.turns[i]%2:
                mid = (t+b)//2
                outlines[new] = ([(l,t),(r,t),(r,b),(l,b)],
                                 [((l,mid),(l+6,mid)),((r,mid),(r-6,mid))])
        site.buildings,site.outlines = footprints,outlines
        a.hulls = [(*self.bounds(*h[:4]),*h[4:]) for h in a.hulls]
        if self.destinations==ORDERS[0]:
            return
        blocks = []
        for x,y in CENTERS:
            blocks.append([row[x-RADIUS:x+RADIUS] for row in site.cells[y-RADIUS:y+RADIUS]])
        for i,j in enumerate(self.destinations):
            if i==j:
                continue
            x,y = CENTERS[j]
            block = blocks[i]
            for _ in range(self.turns[i]):
                block = list(zip(*reversed(block)))
            for v,row in enumerate(block,y-RADIUS):
                site.cells[v][x-RADIUS:x+RADIUS] = row
        site.entities = [self.entity(raw) for raw in site.entities]
        site.blocked = {self.point(*p) for p in site.blocked}
        site.trees = [self.point(*p) for p in site.trees]
        a.anchors = [self.point(*p) for p in a.anchors]
        for b in a.plans+a.structures+a.aisles:
            x,y = b['origin']
            i = sector(x,y)
            if i is not None:
                b['origin'] = self.xy(i,x,y)
                b['turns'] = (b['turns']+self.turns[i])%4
        groups = {}
        for (x,y,tex),vertices in a.groups.items():
            i = sector(x,y)
            if i is not None and self.turns[i]:
                x,y = self.xy(i,x,y)
                rotated = bytearray()
                for u,v,l,t,z,r,g,b,alpha in VERTEX.iter_unpack(vertices):
                    rotated.extend(VERTEX.pack(u,v,*self.xy(i,l,t),z,r,g,b,alpha))
                vertices = rotated
            groups[x,y,tex] = vertices
        a.groups = groups
