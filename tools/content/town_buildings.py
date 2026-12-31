"""Seeded floor plans for the multi-storey lots in Cedar Heights.

Coordinates face into the front door. The 18-unit stair core and 12-unit
hall stay aligned between storeys. The right wing can step back at y=32.
"""
from dataclasses import dataclass

from . import checkpoint as cp
from .town_architecture import AMBER, GLASS, IVORY, RED, STEEL, TEAL
from .town_interiors import furnish

SLATE = (48, 65, 83)
SAGE = (66, 99, 77)
PLASTER = (134, 132, 114)
# Shell, interior floor, trim. Room furniture follows the use of each room.
STYLES = {
    'apartments': (cp.BRICK, cp.PLANK, RED),
    'shopflat': (cp.SIDING, cp.PLANK, SAGE),
    'clinic': (cp.TILE, cp.TILE, TEAL),
    'market': (cp.BRICK, cp.TILE, SAGE),
    'office': (cp.TRIM, cp.TILE, SLATE),
    'depot': (cp.TIN, cp.CONCRETE, AMBER),
}


@dataclass(frozen=True)
class Floor:
    front: str
    rear: str
    # The enclosed rooms have hall doors. Open rooms face the cross-aisle.
    enclosed: tuple = ()


def plan(rng, kind, width, depth=48, floors=2):
    """Assemble rooms by function, then mirror compatible floor plans."""
    if kind=='apartments':
        levels = [Floor('lounge','kitchen',('rear',))]
        for i in range(1,floors):
            other = rng.choice(('lounge','kitchen')) if i==1 else 'desk'
            levels.append(Floor('bedroom',other,('front','rear') if i==2 else ('front',)))
    elif kind=='shopflat':
        levels = [Floor('groceries','checkout'),Floor('lounge','bedroom',('rear',))]
    elif kind=='office':
        levels = [Floor('waiting','records',('rear',)),Floor('desk','desk')]
        if floors==3:
            levels.append(Floor('desk','breakroom',('front','rear')))
    elif kind=='clinic':
        levels = [Floor('registration','waiting'),Floor('ward','nurses',('front',)),
                  Floor('treatment','records',('front','rear'))]
    elif kind=='market':
        levels = [Floor('checkout','groceries'),Floor('stock','breakroom',('rear',))]
    elif kind=='depot':
        levels = [Floor('cargo','cargo'), Floor('void','void')]
    else:
        raise ValueError(f'Unknown Cedar Heights building {kind}')
    for i,level in enumerate(levels):
        if rng.randrange(2) and kind!='clinic':
            enclosed = tuple('front' if room=='rear' else 'rear' for room in level.enclosed)
            levels[i] = Floor(level.rear, level.front, enclosed)
    rear = width
    if width>48 and (kind=='clinic' or (kind!='depot' and rng.randrange(2))):
        rear = 48
    return Building(kind,width,rear,depth,tuple(levels))


@dataclass(frozen=True)
class Building:
    kind: str
    width: int
    rear: int
    depth: int
    levels: tuple

    def emit(self,a,linked=False):
        shell, tile, accent = STYLES[self.kind]
        if self.kind=='apartments' and len(self.levels)==3:
            shell,accent = cp.BLOCK,SLATE
        w,r,d = self.width,self.rear,self.depth
        assert w>=r>=48 and d>=48 and w%6==r%6==d%6==0
        a.ground(0,0,w,d,tile,self.kind)
        if r<w:
            x,y,u,v = a.bounds(r,32,w,d)
            a.site.rect(x,y,u-x,v-y,cp.CONCRETE,ceiling=48)
        shape = [(0,0),(w,0),(w,32),(r,32),(r,d),(0,d)]
        doors = [(24,0,24,6)]
        if linked:
            doors.append((w,24,w-6,24))
        a.outline(shape,doors)
        a.structures.append(dict(name=self.kind.upper(),origin=a.origin,turns=a.turns,
                                 floors=len(self.levels),width=w,depth=d,rear=r,linked=linked,
                                 rooms=[(f.front,f.rear) for f in self.levels]))
        for i,level in enumerate(self.levels):
            z = 12*i
            if i:
                self.deck(a,z,tile)
            self.walls(a,z,shell,accent,linked and i==1)
            self.stairwell(a,i,accent)
            self.rooms(a,level,z,accent)
            self.finish(a,level,z,accent,linked and i==1)
            # Check reachability from the street for landings and each wing.
            for x,y in [(21,9),(21,39),(27,21),(9,39)]:
                a.anchors.append(a.point(x,y,z))
            if i+1<len(self.levels):
                a.anchors.append(a.point(9,9,z))
        h = len(self.levels)*12
        # A continuous cap, without a stair or door onto the roof.
        a.slab(0,0,w,30,h,cp.TIN)
        a.slab(0,30,r,d,h,cp.TIN)
        a.box(-.45,-.48,w+.45,.4,h-.56,h+.3,cp.WHITE,accent)
        self.entry(a,accent)

    def deck(self,a,z,tile):
        # Leave the full stair flight open, with a landing at either end.
        edge = 30 if self.kind=='depot' else self.width
        rear = 30 if self.kind=='depot' else self.rear
        start = 14 if z==12 else 12
        end = start+24
        a.solid(0,0,edge,start,z-.4,z,tile,floor=True)
        a.slab(0,start,2,end,z,tile)
        a.slab(16,start,edge,30,z,tile)
        a.slab(16,30,rear,end,z,tile)
        a.slab(0,end,rear,self.depth,z,tile)
        if self.kind=='depot':
            # A T-shaped mezzanine overlooks the two tall loading bays.
            a.slab(30,18,self.width,30,z,cp.TIN)
            for y in (16,30):
                a.solid(30,y,self.width-2,y+2,z,z+3,cp.TIN,STEEL)
                a.box(30,y,self.width-2,y+2,z+2.6,z+3.16,cp.WHITE,AMBER)
            for y,end in ((2,18),(30,self.depth-2)):
                a.solid(28,y,30,end,z,z+3,cp.TIN,STEEL)
                a.box(28,y,30,end,z+2.6,z+3.16,cp.WHITE,AMBER)

    def walls(self,a,z,shell,accent,bridge):
        w,r,d = self.width,self.rear,self.depth
        # Full-height side wall except where an actual bridge meets level two.
        a.solid(0,2,2,d-2,z,z+12,shell)
        a.solid(w-2,2,w,18 if bridge else 30,z,z+12,shell)
        if bridge:
            a.solid(w-2,18,w,30,z+10,z+12,cp.WHITE,accent)
            a.box(w-2.16,18,w+.16,30,z+9.6,z+10,cp.WHITE,AMBER)
        if r<w:
            a.solid(r,30,w,32,z,z+12,shell)
        a.solid(r-2,30,r,d-2,z,z+12,shell)
        for y,width in ((0,w),(d-2,r)):
            if not y and not z:
                a.solid(0,0,18,2,0,12,shell)
                a.solid(30,0,w,2,0,12,shell)
                a.solid(18,0,30,2,10,12,cp.WHITE,accent)
            else:
                a.solid(0,y,width,y+2,z,z+12,shell)
            # Recessed-looking paired panes, transoms and projecting sills.
            outside = -.05 if y==0 else d+.05
            for x in [3,*([19] if y or z else []),*range(33,width-10,12)]:
                if (self.kind=='depot' and z==0) or (self.kind=='clinic' and z==12 and x==3 and not y):
                    continue
                a.window(x,outside,z,accent,self.kind in ('clinic','office'))
            a.box(-.12,outside-.16,width+.12,outside+.16,z+10.6,z+11.4,cp.WHITE,accent)
        # Long flanks face the arterial even when the entrance faces a side street.
        for x,y in ((0,9),(0,d-10),(w,9),(r,d-10)):
            side = -.06 if x==0 else .06
            a.box(x-.04,y-5,x+.04,y+5,z+3,z+9,cp.WHITE,STEEL)
            for j in (-4.6,.2):
                a.box(x+side-.02,y+j,x+side+.02,y+j+4.4,z+3.4,z+8.6,cp.WHITE,GLASS)
            a.box(x-.32,y-5.3,x+.32,y+5.3,z+2.65,z+3.1,cp.WHITE,accent)

    def finish(self,a,level,z,accent,bridge):
        # Light from opaque glazing is baked into the panels. The backing
        # walls remain solid for both bullets and infected line of sight.
        w,r,d = self.width,self.rear,self.depth
        if self.kind=='depot':
            if z:
                for y in (6,37):
                    a.box(31,y,w-2,y+1,z+8,z+10,cp.TIN,STEEL)
                    a.box(34,y,w-4,y+1,z+7.8,z+8,cp.WHITE,(194,178,118))
            return
        for y,end,width in ((2,30,w),(30,d-2,r)):
            x=width-2
            paint = (123,136,129) if self.kind=='clinic' else (120,112,95)
            if bridge and y==2:
                end=18
            a.face(((x-.03,y,z),(x-.03,end,z),(x-.03,end,z+11),(x-.03,y,z+11)),
                   cp.WHITE,paint)
            a.box(x-.15,y,x,end,z+.08,z+.62,cp.WHITE,STEEL)
            center = 9 if y==2 else d-10
            a.box(x-.12,center-5,x-.06,center+5,z+3,z+9,cp.WHITE,STEEL)
            for offset in (-4.62,.18):
                a.box(x-.17,center+offset,x-.12,center+offset+4.45,z+3.35,z+8.65,
                      cp.WHITE,(86,114,119))
            a.box(x-.6,center-5.25,x,center+5.25,z+2.8,z+3.1,cp.WHITE,IVORY)
            if self.kind in ('apartments','shopflat') and (z or self.kind=='apartments'):
                for edge in (center-5.2,center+3.9):
                    a.box(x-.48,edge,x-.21,edge+1.3,z+2,z+9.4,cp.WHITE,accent)
            a.box(33,center-1,39,center+.2,z+10.78,z+10.98,cp.WHITE,(190,176,138))
        # Back wall of the hall has a matching window beyond the stair return.
        a.window(19,d-2.08,z,accent,False,interior=True)
        if level.rear=='bedroom' or level.front=='bedroom':
            y=32 if level.rear=='bedroom' else 2
            x=(r if y==32 else w)-13
            a.box(x-1,y+.4,x+1,y+2.4,z,z+1.8,cp.PLANK)
            a.box(x-.11,y+1.3,x+.11,y+1.5,z+1.8,z+3.2,cp.WHITE,STEEL)
            a.box(x-.7,y+.7,x+.7,y+2.1,z+3.1,z+4.1,cp.WHITE,(182,147,96))

    def entry(self,a,accent):
        # Only the street entrance has a canopy. Keep Apex headroom underneath.
        a.box(15,-4.4,33,.2,10,10.65,cp.AWNING if self.kind in ('market','shopflat') else cp.WHITE,accent)
        for x in (17,30):
            a.box(x,-.45,x+1,.1,0,10,cp.WHITE,accent)
            a.box(x,-.55,x+1,-.43,6,8,cp.WHITE,(190,164,112))
        a.box(18,-3,30,2,.02,.05,cp.STRIPE if self.kind=='depot' else cp.TRIM)
        if self.kind in ('clinic','market','depot'):
            a.sign(24,-4.5,10,self.kind.upper())
        if self.kind=='clinic':
            for dx,dz in ((3,.85),(.85,3)):
                a.box(9-dx,-.55,9+dx,-.28,18-dz,18+dz,cp.WHITE,RED)
            for x in (0,self.width-2):
                a.box(x,-.45,x+2,0,0,36,cp.WHITE,IVORY)
            a.box(4,-.24,14,0,14.2,21.95,cp.WHITE,IVORY)
        elif self.kind=='depot':
            a.box(32,-.18,self.width-3,.05,0,10,cp.STEELBLUE)
            for h in range(1,10):
                a.box(32,-.25,self.width-3,-.18,h,h+.12,cp.WHITE,STEEL)
            a.box(32,-.26,self.width-3,-.19,.12,.85,cp.STRIPE)
        elif self.kind=='office':
            for x in range(2,self.width,12):
                a.box(x,-.7,x+.7,0,0,12*len(self.levels),cp.WHITE,SLATE)
        elif self.kind in ('apartments','shopflat'):
            # Brick piers, entry mailboxes and shallow Juliet balcony rails.
            for x in (1,self.width-2):
                a.box(x,-.5,x+1,.1,0,12*len(self.levels),cp.TRIM)
            for i in range(1,len(self.levels)):
                for x in range(33,self.width-10,12):
                    for j in range(0,11,2):
                        a.box(x+j,-1,x+j+.17,-.8,12*i+2.5,12*i+5,cp.WHITE,STEEL)
                    a.box(x,-1,x+10.2,-.7,12*i+4.9,12*i+5.2,cp.WHITE,STEEL)
            for x in (12,14,16):
                for h in (3,4.5):
                    a.box(x,2,x+1.8,2.5,h,h+1.4,cp.WHITE,STEEL)
                    a.box(x+.3,2.5,x+1.5,2.54,h+.75,h+.95,cp.WHITE,IVORY)

    def stairwell(self,a,i,accent):
        z = i*12
        a.solid(16,12,18,36,z,z+11,cp.WHITE,PLASTER)
        a.box(18,12,18.09,36,z+2.4,z+3.2,cp.WHITE,accent)
        a.marker(17,12,z+4,str(i+1),accent)
        a.marker(9,self.depth-2,z+3,str(i+1),accent)
        if i+1==len(self.levels):
            a.solid(2,10,16,12,z,z+3,cp.TRIM)
            a.box(2,10,16,12,z+2.8,z+3.16,cp.WHITE,accent)
            return
        # Stagger stacked flights by one tread for Apex headroom. Each
        # step has a full riser so the engine detects it as a step up.
        start = 14 if i==0 else 12
        for j in range(12):
            y,h=start+2*j,z+j+1
            a.solid(2,y,16,y+2,h-1,h,cp.TRIM,floor=True)
            a.box(2,y-.05,16,y+.23,h-.18,h+.02,cp.WHITE,AMBER)
        if i==0:
            a.solid(2,34,16,36,0,10,cp.WHITE,PLASTER)
        for x in (2.28,15.72):
            a.face(((x,start,z+4.5),(x,start+24,z+16.5),(x,start+24,z+16),(x,start,z+4)),cp.WHITE,accent)

    def rooms(self,a,level,z,accent):
        # Wayfinding stripe follows the route back to the next stair flight.
        a.box(20,8,20.35,41,z+.015,z+.04,cp.WHITE,accent)
        for y in (7,37):
            a.box(19,y,26,y+1.25,z+10.7,z+10.95,cp.WHITE,(185,175,134))
        for side,use,start,width in (('front',level.front,2,self.width),
                                     ('rear',level.rear,32,self.rear)):
            if use=='void':
                continue
            if side in level.enclosed:
                end=16 if side=='front' else self.depth-2
                cut=16 if side=='front' else 30
                a.solid(30,cut,width-2,cut+2,z,z+11,cp.WHITE,PLASTER)
                for y,v in ((start,start+4),(start+12,end)):
                    a.solid(30,y,32,v,z,z+11,cp.WHITE,PLASTER)
                    a.box(29.9,y,32.1,v,z+2.5,z+3.1,cp.WHITE,accent)
                a.solid(30,start+4,32,start+12,z+10,z+11,cp.WHITE,accent)
            furnish(a,use,width,start,z,accent)
            a.anchors.append(a.point(33,start+7,z))
