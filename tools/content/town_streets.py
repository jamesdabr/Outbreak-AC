"""Blackwood's roads and the four neighborhoods between the hubs and exits."""
from random import Random

from . import checkpoint as cp
from .town_architecture import AMBER, GLASS, IVORY, RED, STEEL, TEAL
from .town_interiors import OAK, bed, couch, counter, shelving


class TownSite(cp.Site):
    """Route the cross-town streets before grading any building plots."""

    # A crouch-sized door can strand the Apex outside an occupied room.
    door_height = route_height = 10

    def truck(self, x, y):
        # Keep the convoy clear of the movable northern district's south seam.
        super().truck(x, 348 if (x,y)==(730,332) else y)

    def __init__(self, seed):
        super().__init__()
        self.seed = seed
        self.streets = []

    def rect(self, x, y, w, h, surface, floor=0, wall=None, ceiling=32, roof=cp.SKY, upper=None):
        # At a transition into taller outdoor space the renderer draws the
        # lower cell's upper wall. Keep that face sky even after regrading
        # the roads beside a three-storey lot. Preserve real roof fascias.
        if upper is None and ceiling==32 and roof==cp.SKY:
            upper = cp.SKY
        super().rect(x,y,w,h,surface,floor,wall,ceiling,roof,upper)

    def street(self, points, width=16, surface=cp.ROAD):
        self.streets.append(tuple(points))
        self.road(points,width,surface)

    def houses(self):
        # The middle pairs are built in three dimensions after road grading.
        for x in (356,668):
            for y in (350,628):
                if (x,y)==(356,350):
                    # Cedar grading reaches y=356. Place this house once
                    # that work is complete to keep its north wall intact.
                    continue
                self.building(x,y,34,34,cp.SIDING,'house')

    def roads(self):
        # Objective and spawn positions are shared by all rooms. Change the
        # bends and junctions *between* those anchors with each town seed.
        for east in (False, True):
            rng = Random(f'{self.seed}/bypass/{east}')
            x = (lambda i: cp.SIZE-i) if east else (lambda i: i)
            surface = cp.ROAD if east else cp.DIRT
            route = [(144,144),(144,320)]
            route.extend(rng.choice(([(176,396)],[(144,360),(176,360),(176,395)])))
            route.extend([(176,504),(176,628)])
            route.extend(rng.choice(([(144,704)],[(176,704),(144,742)])))
            route.append((144,880))
            self.street([(x(a),b) for a,b in route],14,surface)
            for y,cross in ((144,320),(880,704)):
                approach = rng.choice((252,272,302))
                # A ring road or a spur into the radial street, with a
                # second approach from the corner spawn in either case.
                bend = rng.choice((0,54,90))
                fork = y+(bend if y==144 else -bend)
                self.street([(x(144),y),(x(approach),fork),(x(320),fork),
                             (x(320),cross)],14,cp.DIRT)
                self.street([(x(144),y),(x(approach),cross)],18)

        # Each half of a crossroad can swing towards the task or towards
        # the residential blocks. Keep the exit approaches tied in at 320/704.
        for y,sign in ((320,-1),(704,1)):
            rng = Random(f'{self.seed}/avenue/{y}')
            for end in (144,880):
                side = 1 if end<512 else -1
                elbow = end+176*side
                lane = y+sign*rng.choice((0,12,18))
                path = [(end,y),(elbow,y),(elbow+40*side,lane),(512-42*side,lane),(512,y)]
                self.street(path,20)
                if lane!=y and rng.randrange(2):
                    self.street([(elbow,y),(512,y)],10,cp.DIRT)
        self.street([(512,80),(512,944)],32)


# Material, trim, interior function. Narrow shop bays leave two six-unit
# lanes between the fixtures, including at the doors.
FRONTAGES = {
    'bakery': (cp.BRICK,AMBER),
    'laundry': (cp.TILE,TEAL),
    'toolshop': (cp.TIN,RED),
    'feedstore': (cp.PLANK,OAK),
    'pharmacy': (cp.WHITE,TEAL),
    'lockup': (cp.STEELBLUE,AMBER),
}


def townhouse(a,trim,depth):
    """An offset back door below a transverse stair and a street-facing study."""
    d = depth
    a.ground(0,0,48,d,cp.PLANK,'house')
    a.outline([(0,0),(48,0),(48,d),(0,d)],[(24,0,24,6),(12,d,12,d-6)])
    a.structures.append(dict(name='TOWNHOUSE',origin=a.origin,turns=0,floors=2,
                             width=48,depth=d,linked=False,rear=48,service=(12,d),
                             rooms=[('lounge','kitchen'),('desk','bedroom')]))
    for z in (0,12):
        for x in (0,46):
            a.solid(x,2,x+2,d-2,z,z+12,cp.BRICK)
        a.portals(0,48,d-2,z,[] if z else [(6,18)],cp.BRICK,trim)
        if z:
            a.solid(0,0,48,2,z,z+3.5,cp.BRICK)
            a.solid(0,0,48,2,z+8,z+12,cp.BRICK)
            for x,u in ((0,30),(42,48)):
                a.solid(x,0,u,2,z+3.5,z+8,cp.BRICK)
            a.box(29,-.45,43,2.25,z+3,z+3.5,cp.WHITE,IVORY)
            a.window(18,-.1,z,trim,False)
        else:
            a.portals(0,48,0,z,[(18,30)],cp.BRICK,trim)
            a.window(32,-.1,z,trim,False)
        a.window(4,-.1,z,trim,False)
        a.window(32,d+.08,z,trim,False)
        a.solid(12,22,36,24,z,z+11,cp.PLANK)
        a.solid(12,38,36,40,z,z+11,cp.PLANK)
        for j in (7,18,d-6):
            a.box(20,j,26,j+.4,z+10.75,z+11,cp.WHITE,(190,171,141))
    a.solid(0,0,14,d,11.6,12,cp.PLANK,floor=True)
    a.slab(14,0,38,24,12,cp.PLANK)
    a.slab(14,38,38,d,12,cp.PLANK)
    a.slab(38,0,48,d,12,cp.PLANK)
    # Rotate the standard stair and its collision in the same coordinate frame.
    x,y = a.origin
    a.place(x,y,3)
    a.flight(-38,-24,14,1,0)
    a.place(x,y,0)
    a.solid(34,24,36,38,0,10,cp.PLANK)
    a.solid(12,24,14,38,12,15,cp.TRIM)
    a.marker(41,22,16,'2',trim)
    couch(a,4,5,0,trim)
    counter(a,32,5,0,12,IVORY)
    counter(a,29,d-5,0,14,STEEL)
    a.box(5,10,15,18,.02,.05,cp.WHITE,trim)
    bed(a,4,4,12,False)
    a.solid(16,2,18,12,12,23,cp.PLANK)
    counter(a,19,3,12,10,IVORY,True)
    shelving(a,20,d-5,12,16,(OAK,STEEL,trim))
    a.slab(0,0,48,d,24,cp.TIN)
    a.box(-.6,-.5,48.6,.1,23.3,25,cp.WHITE,trim)
    a.box(15,-5,33,0,10,10.7,cp.SHINGLE)
    a.box(4,d,19,d+3,10,10.6,cp.SHINGLE)
    a.box(4,6,8,10,24,29,cp.BRICK)
    a.box(3.6,5.6,8.4,10.4,28,29,cp.TRIM)
    for pt in ((21,9,0),(9,21,0),(9,33,0),(9,d+3,0),(39,33,12),
               (39,9,12),(21,15,12),(9,15,12),(21,d-9,12)):
        a.anchors.append(a.point(*pt))


def homes(districts):
    rng = districts.stream('townhouses')
    districts.house(356,363,'cedar-edge')
    for center in (470,554):
        for y,roll in ((345,377),(621,655)):
            a = districts.a
            depth = rng.choice((54,60)) if y==345 else 54
            districts.parcel(center-21,y,0,(-3,-6,51,depth+6))
            townhouse(a,rng.choice((TEAL,RED,OAK,STEEL)),depth)
            # Keep the guaranteed weapons in the lobby. The optional roll
            # earns a trip to the upstairs study, overlooking the front yard.
            for start,target in ((roll-19,9),(roll-11,15)):
                districts.drops[center,start] = a.point(21,target)
            districts.drops[center,roll] = a.point(21,15,12)


def frontage(a,use,length):
    shell,trim = FRONTAGES[use]
    d = length
    h = 14 if use in ('lockup','toolshop','feedstore') else 12
    a.ground(0,0,24,d,cp.CONCRETE if h==14 else cp.TILE,use)
    a.outline([(0,0),(24,0),(24,d),(0,d)],[(12,0,12,6),(12,d,12,d-6)])
    for j in (0,d-2):
        for l in (0,18):
            a.solid(l,j,l+6,j+2,0,h,shell)
        a.solid(6,j,18,j+2,10,h,shell)
        a.box(6,j,18,j+2,.02,.06,cp.TRIM)
    for x in (0,22):
        a.solid(x,2,x+2,d-2,0,h,shell)
    a.slab(0,0,24,d,h,cp.TIN)
    a.box(-.3,-.4,24.3,0,h-.6,h+.5,cp.WHITE,trim)
    if h==14:
        # Ribbed warehouse doors rolled up above head height.
        for i in range(6):
            a.box(6,-.25,18,0,10+i*.56,10.28+i*.56,cp.TIN,trim)
        for j in range(4,d-2,12):
            a.box(1,j,23,j+.5,h-2,h-1,cp.WHITE,STEEL)
    else:
        for x in (1,19):
            a.box(x,-.1,x+4,.04,2.5,9,cp.WHITE,GLASS)
            a.box(x-.3,-.45,x+4.3,0,2,2.5,cp.WHITE,IVORY)
        for x in range(0,24,3):
            a.box(x,-4,x+3,0,10,10.55,cp.WHITE,trim if x%2 else IVORY)
        if use=='pharmacy':
            for dx,dz in ((2,.6),(.6,2)):
                a.box(3-dx,-.26,3+dx,-.16,6-dz,6+dz,cp.WHITE,RED)
    for y in range(4,d-9,14):
        a.box(9,y+2,15,y+2.6,h-1.5,h-1,cp.WHITE,(187,173,130))
        if use=='laundry':
            # Stack dryers over washers. A single row would leave a flat
            # perch above Walker reach with room to stand under the roof.
            for x in (2,18):
                for j in (y,y+4):
                    a.solid(x,j,x+4,j+4,0,10,cp.WHITE,IVORY)
                    side = x+4 if x==2 else x
                    for z in (0,5):
                        a.box(side-.13,j+.5,side+.13,j+3.5,z+1,z+4,cp.WHITE,GLASS)
                        a.box(side-.14,j+1,side+.14,j+2,z+4.2,z+4.6,cp.WHITE,TEAL)
        elif use=='toolshop':
            # A wall of hand tools faces the long assembly bench.
            a.solid(2,y,6,y+10,0,2,cp.PLANK)
            a.box(2,y,2.3,y+10,2,8,cp.TIN,STEEL)
            for j in range(y+1,y+10,2):
                a.box(2.31,j,2.62,j+.35,3.5,6.5,cp.PLANK)
                a.box(2.31,j-.5,2.7,j+1,6,6.7,cp.WHITE,AMBER)
            a.solid(18,y,22,y+4,0,10,cp.TIN,RED)
            for z in range(1,10):
                a.box(17.8,y+.4,18,y+3.6,z,z+.16,cp.TIN)
        elif use in ('pharmacy','bakery'):
            counter(a,2,y+3,0,4,trim,use!='bakery')
            shelf = (OAK,AMBER,IVORY) if use=='bakery' else (trim,IVORY,STEEL)
            for j in (y,y+6):
                shelving(a,18,j,0,4,shelf)
            if use=='bakery':
                a.solid(2,y+6,6,y+10,0,10,cp.TIN)
                for z in (1,3,5):
                    a.box(6,y+6.4,6.12,y+9.6,z,z+1.5,cp.WHITE,STEEL)
        elif use=='feedstore':
            for x in (2,18):
                a.solid(x,y,x+4,y+10,0,11,cp.HAY)
                for z in (2,6,10):
                    a.box(x-.1,y,x+4.1,y+10,z,z+.45,cp.WHITE,trim)
        else:
            # Ribbed storage doors with low pull handles on both sides.
            for x in (2,20):
                a.solid(x,y,x+2,y+10,0,11,cp.STEELBLUE)
                for z in range(1,10,2):
                    a.box(x-.08,y,x+2.08,y+10,z,z+.18,cp.TIN)
                a.box(x-.14,y+3,x+2.14,y+7,2,2.4,cp.WHITE,AMBER)
    for y in range(-3,d+6,6):
        a.anchors.append(a.point(9,y))
    a.aisles.append(dict(name=use,origin=a.origin,turns=a.turns,width=24,depth=d,cross=False))


def neighborhoods(districts):
    """Subdivide road frontage before selecting tenants or applying density."""
    a = districts.a
    for x,y,uses in (
        (239,351,('laundry','pharmacy','bakery','toolshop')),
        (719,351,('toolshop','pharmacy','lockup','feedstore')),
        (245,609,('feedstore','bakery','laundry','lockup')),
        (719,609,('lockup','toolshop','bakery','laundry')),
    ):
        rng = districts.stream(f'block/{x}/{y}')
        # A long building terminates a street, two small buildings make a
        # four-way junction. The opposite axis stays open around a pursuit.
        # The south-west Rogue pad needs the gap in the first row.
        kind = rng.choice(['west','east','south','cross']+([] if (x,y)==(245,609) else ['north']))
        district = list(uses)
        rng.shuffle(district)
        surface = cp.DIRT if district[0]=='feedstore' else cp.CONCRETE
        districts.clear(x-5,y-6,x+71,y+72,surface)
        cx,cy = x+33,y+33
        left,right = (176,320) if x<512 else (704,848)
        # Connect to the nearest road without cutting the ranger lodge or
        # freight depot. Eastward branches swing around their loading yards.
        lo = x if kind=='west' else left
        hi = x+66 if kind=='east' else right
        if x>512 and hi==848:
            cross = 386 if y<512 else cy-12
            districts.lane([(785,cy),(785,cross),(hi,cross)],cp.ROAD,8)
            hi=785
        districts.lane([(lo,cy),(hi,cy)],cp.ROAD,10)
        top,bottom = (320,426) if y<512 else (600,704)
        districts.lane([(cx,y if kind=='north' else top),
                        (cx,y+66 if kind=='south' else bottom)],cp.ROAD,10)
        a.crossings.append((cx,cy,kind))
        lots = [(0,0),(42,0),(0,42),(42,42)]
        layouts = []
        if kind!='cross':
            vertical = kind in ('west','east')
            side = 42 if kind in ('east','south') else 0
            lots = [(u,v) for u,v in lots if (u if vertical else v)!=side]
            layouts.append((side if vertical else 0,0 if vertical else side,66,0 if vertical else 1))
        rng.shuffle(lots)
        for i,j in lots:
            layouts.append((i,j,24,rng.randrange(2)))
        for index,(i,j,length,turn) in enumerate(layouts):
            # Never rotate the through room away from both street mouths.
            if index>=districts.density and not (districts.density==3 and kind=='cross'):
                break
            a.place(x+i+(length if turn else 0),y+j,turn)
            frontage(a,district[index],length)
