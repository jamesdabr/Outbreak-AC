"""Seeded floor plans for the multi-storey lots in Blackwood.

Coordinates face into the front door. A linked block, a walk-up and a
through shop can share furnishings without sharing a circulation plan.
"""
from dataclasses import dataclass

from . import checkpoint as cp
from .town_architecture import AMBER, GLASS, IVORY, RED, STEEL, TEAL
from .town_interiors import LINEN, OAK, bed, couch, counter, furnish, shelving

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
    'dispatch': (cp.STEELBLUE, cp.CONCRETE, AMBER),
    'hayloft': (cp.BARN, cp.PLANK, IVORY),
    'farmhouse': (cp.SIDING, cp.PLANK, SAGE),
    'school': (cp.BRICK, cp.TILE, SLATE),
    'hospital': (cp.WHITE, cp.TILE, TEAL),
    'diner': (cp.TILE, cp.TILE, RED),
}


@dataclass(frozen=True)
class Floor:
    front: str
    rear: str
    # The enclosed rooms have hall doors. Open rooms face the cross-aisle.
    enclosed: tuple = ()


def plan(rng, kind, width, depth=48, floors=2, *, extension=0):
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
    elif kind=='hayloft':
        levels = [Floor('hay','stalls'),Floor('void','void')]
    elif kind=='dispatch':
        levels = [Floor('parts','checkout'),Floor('desk','radio',('rear',))]
    elif kind=='farmhouse':
        levels = [Floor('kitchen','lounge'),Floor('bedroom','desk',('front','rear'))]
    elif kind=='school':
        levels = [Floor('lockers','classroom'),Floor('classroom','library',('front','rear'))]
    elif kind=='hospital':
        levels = [Floor('registration','treatment'),Floor('ward','ward',('rear',))]
    elif kind=='diner':
        return Diner(kind,width,24,depth,(Floor('booths','kitchen'),
                                           Floor('bedroom','lounge',('front',))))
    else:
        raise ValueError(f'Unknown Blackwood building {kind}')
    for i,level in enumerate(levels):
        if rng.randrange(2) and kind!='clinic':
            enclosed = tuple('front' if room=='rear' else 'rear' for room in level.enclosed)
            levels[i] = Floor(level.rear, level.front, enclosed)
    rear = width
    if width>48 and (kind=='clinic' or (kind not in ('depot','hayloft','hospital') and rng.randrange(2))):
        rear = 48
    return Building(kind,width,rear,depth,tuple(levels),extension)


@dataclass(frozen=True)
class Building:
    kind: str
    width: int
    rear: int
    depth: int
    levels: tuple
    extension: int = 0

    def wings(self):
        if not self.extension:
            return ()
        # Local left/right walls, internal door and outer street door.
        if self.kind=='hospital':
            return ((0,30,18,6),(self.width-24,self.width,self.width-18,self.width-18))
        return ((0,36,18,6),)

    def emit(self,a,linked=False):
        shell, tile, accent = STYLES[self.kind]
        if self.kind=='apartments' and len(self.levels)==3:
            shell,accent = cp.BLOCK,SLATE
        w,r,d = self.width,self.rear,self.depth
        assert w>=r>=48 and d>=48 and w%6==r%6==d%6==0
        a.ground(0,0,w,d+self.extension,tile,self.kind)
        if r<w:
            x,y,u,v = a.bounds(r,32,w,d)
            a.site.rect(x,y,u-x,v-y,cp.CONCRETE,ceiling=a.ceiling)
        shape = [(0,0),(w,0),(w,32),(r,32),(r,d)]
        doors = [(24,0,24,6)]
        end = r
        for l,b,door,exit_x in reversed(self.wings()):
            if b<end:
                x,y,u,v = a.bounds(b,d,end,d+self.extension)
                a.site.rect(x,y,u-x,v-y,cp.CONCRETE,ceiling=a.ceiling)
                shape.append((b,d))
            shape.extend([(b,d+self.extension),(l,d+self.extension),(l,d)])
            doors.append((exit_x+6,d+self.extension,exit_x+6,d+self.extension-6))
            end = l
        if end:
            shape.append((0,d))
        if linked:
            doors.append((w,24,w-6,24))
        a.outline(shape,doors)
        a.structures.append(dict(name=self.kind.upper(),origin=a.origin,turns=a.turns,
                                 floors=len(self.levels),width=w,depth=d,rear=r,linked=linked,
                                 rooms=[(f.front,f.rear) for f in self.levels],
                                 extension=self.extension,wings=list(self.wings())))
        for i,level in enumerate(self.levels):
            z = 12*i
            if i:
                self.deck(a,z,tile)
            self.walls(a,z,shell,accent,linked and i==1)
            self.stairwell(a,i,accent)
            self.rooms(a,level,z,accent)
            self.finish(a,level,z,accent,linked and i==1)
            for wing in self.wings():
                self.add_wing(a,z,shell,tile,accent,*wing)
            # Check reachability from the street for landings and each wing.
            for x,y in [(21,9),(21,39),(27,21),(9,39)]:
                a.anchors.append(a.point(x,y,z))
            if i+1<len(self.levels):
                a.anchors.append(a.point(9,9,z))
        h = len(self.levels)*12
        if self.kind=='hospital' and self.extension:
            # A stretcher stair in the courtyard shortens the pursuit from
            # the far ward. A defender at the lobby cannot watch this turn.
            a.slab(32,d,46,d+6,12,cp.TIN)
            a.landing(39,d+30,0,-1)
            for x in (31,45):
                a.solid(x,d,x+2,d+6,12,15,cp.TIN,TEAL)
            a.box(33,d,45,d+1,12.02,12.05,cp.STRIPE)
            for point in ((39,d+33,0),(39,d+3,12),(39,d-9,12)):
                a.anchors.append(a.point(*point))
        # A continuous cap, without a stair or door onto the roof.
        a.slab(0,0,w,30,h,cp.TIN)
        a.slab(0,30,r,d,h,cp.TIN)
        a.box(-.45,-.48,w+.45,.4,h-.56,h+.3,cp.WHITE,accent)
        self.entry(a,accent)

    def add_wing(self,a,z,shell,tile,accent,l,r,door,exit_x):
        """Continue a floor into a wing. Only its ground floor opens outdoors."""
        d = self.depth
        end = d+self.extension
        a.slab(l,d,r,end,z+12,tile if z+12<len(self.levels)*12 else cp.TIN)
        for x in (l,r-2):
            a.solid(x,d,x+2,end-2,z,z+12,shell)
        a.portals(l,r,end-2,z,[] if z else [(exit_x,exit_x+12)],shell,accent)
        if z:
            # An upper window covers the outer yard, leaving a blind side
            # on the courtyard approach and no unsupported upstairs door.
            a.window(l+3,end+.07,z,accent,False)
            a.window(r-13,end+.07,z,accent,False)
        else:
            a.box(exit_x-1,end,exit_x+13,end+3,10,10.5,cp.WHITE,accent)
            a.anchors.append(a.point(exit_x+3,end+3))
        for x in (door+9 if l else door+3,exit_x+9):
            a.anchors.append(a.point(x,d+9,z))
        a.box(l+2,d+2,r-2,d+2.6,z+10.7,z+11,cp.WHITE,(191,174,134))
        if self.kind=='hospital':
            x = l+2
            for y in (d+3,end-10):
                bed(a,x,y,z,True)
                a.box(x,y-1,x+8,y-.55,z+1,z+6,cp.WHITE,TEAL)
                a.solid(x,y-2,x+8,y,z,z+6,cp.WHITE,TEAL)
            # A shared treatment wall with a central oxygen line.
            a.box(x,d+1,x+.25,end-3,z+8,z+8.4,cp.WHITE,AMBER)
        elif self.kind=='school':
            if z:
                for y in (d+2,end-5):
                    shelving(a,l+2,y,z,14,(TEAL,RED,OAK,IVORY))
            else:
                for y in (d+3,end-9):
                    counter(a,r-10,y,0,8,STEEL,True)
                a.box(l+2,d+1,l+2.4,end-2,3,8,cp.WHITE,(32,62,52))
        elif z:
            bed(a,r-11,d+3,z,False)
            couch(a,l+3,end-8,z,TEAL)
            a.portals(l+2,r-2,d+12,z,[(12,24)],cp.PLANK)
        else:
            # Laundry machines under the apartments with a through lobby.
            for y in (d+2,d+8,d+14):
                a.solid(r-8,y,r-2,y+6,0,10,cp.WHITE,IVORY)
                for h in (0,5):
                    a.box(r-8.1,y+1,r-8,y+5,h+1,h+4,cp.WHITE,STEEL)
                    a.box(r-8.2,y+1.5,r-8.1,y+4.5,h+1.4,h+3.6,cp.WHITE,GLASS)
                    a.box(r-8.2,y+1,r-8.1,y+2,h+4.3,h+4.6,cp.WHITE,AMBER)

    def deck(self,a,z,tile):
        # Leave the full stair flight open, with a landing at either end.
        loft = self.kind in ('depot','hayloft')
        edge = 30 if loft else self.width
        rear = 30 if loft else self.rear
        start = 14 if z==12 else 12
        end = start+24
        a.solid(0,0,edge,start,z-.4,z,tile,floor=True)
        a.slab(0,start,2,end,z,tile)
        a.slab(16,start,edge,30,z,tile)
        a.slab(16,30,rear,end,z,tile)
        a.slab(0,end,rear,self.depth,z,tile)
        if loft:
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
            if y and self.extension:
                gaps = [(p,p+12) for _,_,p,_ in self.wings()]
                if self.kind=='hospital' and z==12:
                    gaps.insert(1,(32,44))
                a.portals(0,width,y,z,gaps,shell,accent)
                continue
            if not y and not z:
                a.solid(0,0,18,2,0,12,shell)
                a.solid(30,0,w,2,0,12,shell)
                a.solid(18,0,30,2,10,12,cp.WHITE,accent)
            elif not y and self.kind=='dispatch':
                # A real observation slit overlooks the motor pool. The gap
                # is below body height and cannot become an upstairs exit.
                a.solid(0,0,30,2,z,z+12,shell)
                a.solid(30,0,w-2,2,z,z+3.6,shell)
                a.solid(30,0,w-2,2,z+8,z+12,shell)
                a.solid(w-2,0,w,2,z,z+12,shell)
                a.box(30,-.25,w-2,2.3,z+3.2,z+3.6,cp.WHITE,accent)
            else:
                a.solid(0,y,width,y+2,z,z+12,shell)
            # Recessed-looking paired panes, transoms and projecting sills.
            outside = -.05 if y==0 else d+.05
            for x in [3,*([19] if y or z else []),*range(33,width-10,12)]:
                if not y and self.kind=='dispatch' and z and x>=30:
                    continue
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
        if self.kind in ('depot','hayloft'):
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
        if not self.extension:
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
        if self.kind in ('clinic','market','depot','school','hospital','hayloft'):
            a.sign(24,-4.5,10,{'hospital':'CLINIC','hayloft':'DAIRY'}.get(self.kind,self.kind.upper()))
        if self.kind in ('clinic','hospital'):
            for dx,dz in ((3,.85),(.85,3)):
                a.box(9-dx,-.55,9+dx,-.28,18-dz,18+dz,cp.WHITE,RED)
            for x in (0,self.width-2):
                a.box(x,-.45,x+2,0,0,12*len(self.levels),cp.WHITE,IVORY)
            a.box(4,-.24,14,0,14.2,21.95,cp.WHITE,IVORY)
        elif self.kind in ('hayloft','farmhouse'):
            # A steep ridge and weatherboards over the solid ceiling.
            w,d = self.width,self.depth
            for x in (-1,w+1):
                a.face(((x,-1,24),(x,d+1,24),(w/2,d+1,31),(w/2,-1,31)),
                       cp.SHINGLE,IVORY)
                for y in (-1,d+1):
                    a.face(((x,y,24),(w/2,y,24),(w/2,y,31),(x,y,24)),STYLES[self.kind][0],IVORY)
            if self.kind=='farmhouse':
                a.box(1,-6,w-1,0,10,11,cp.SHINGLE)
                for x in (3,15,w-4):
                    a.solid(x-1,-6,x+1,-4,0,10,cp.WHITE)
            else:
                for x in (2,w-16):
                    a.box(x,-.6,x+14,0,0,11,cp.BARN)
                    for start,end in ((1,10),(10,1)):
                        a.face(((x,-.65,start),(x+14,-.65,end),(x+14,-.65,end+.7),
                                (x,-.65,start+.7)),cp.WHITE,IVORY)
        elif self.kind=='school':
            for x in (0,14,32,self.width-2):
                a.box(x,-1,x+2,0,0,25,cp.TRIM)
            a.box(14,-1,34,0,24,27,cp.BRICK)
            a.box(13,-1.3,35,.4,26.7,27.4,cp.TRIM)
            # Clock over the school entrance.
            a.box(20,-.4,28,0,14,22,cp.WHITE,STEEL)
            a.box(20.4,-.5,27.6,-.4,14.4,21.6,cp.WHITE,IVORY)
            a.box(23.8,-.65,24.2,-.5,17.8,21,cp.WHITE,STEEL)
            a.box(21.7,-.65,24,-.5,17.8,18.2,cp.WHITE,STEEL)
        elif self.kind in ('diner','dispatch'):
            a.box(0,-3,self.width,0,10,11,cp.AWNING if self.kind=='diner' else cp.STRIPE)
            if self.kind=='diner':
                # Red enamel fascia and a projecting diner marquee.
                for x,u in ((0,17),(31,self.width)):
                    a.box(x,-.24,u,0,0,2.5,cp.WHITE,RED)
                    a.box(x,-.35,u,0,2,2.4,cp.TIN)
                a.box(14,-4.8,34,-3.3,9.8,14,cp.TIN)
                a.box(14.3,-4.9,33.7,-4.8,10.1,13.7,cp.WHITE,RED)
                for i,glyph in enumerate(('65556','72227','55775','74747','65655')):
                    for j,bits in enumerate(glyph):
                        for k in range(3):
                            if int(bits)&(4>>k):
                                x,h=32.5-3.75*i-k*.72,13.45-j*.64
                                a.face(((x,-5,h),(x-.7,-5,h),(x-.7,-5,h-.6),(x,-5,h-.6)),cp.WHITE,IVORY)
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
        a.flight(2,16,start,1,z)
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


class Diner(Building):
    """A narrow counter-service diner with a single-storey scullery out back."""

    def emit(self,a,linked=False):
        w,d = self.width,self.depth
        assert not linked and w in (42,48) and d in (60,66)
        a.ground(0,0,w,d,cp.TILE,self.kind)
        x,y,u,v = a.bounds(24,48,w,d)
        a.site.rect(x,y,u-x,v-y,cp.CONCRETE,ceiling=a.ceiling)
        a.outline([(0,0),(w,0),(w,48),(24,48),(24,d),(0,d)],
                  [(24,0,24,6),(12,d,12,d-6)])
        a.structures.append(dict(name='DINER',origin=a.origin,turns=a.turns,
                                 floors=2,width=w,depth=d,rear=24,linked=False,
                                 rooms=[(f.front,f.rear) for f in self.levels],
                                 stair=w-9,service=(12,d)))
        for z in (0,12):
            a.portals(0,w,0,z,[] if z else [(18,30)],cp.TILE,RED)
            a.solid(0,2,2,46 if z else d-2,z,z+12,cp.TILE)
            a.solid(w-2,2,w,46,z,z+12,cp.TILE)
            for x in (4,w-11):
                a.window(x,-.08,z,RED,False)
            for j in (6,18,30):
                for h in (3,8):
                    a.box(-.24,j,-.01,j+10,z+h,z+h+.4,cp.WHITE,RED)
                a.box(-.1,j,.02,j+10,z+3.4,z+8,cp.WHITE,GLASS)
                a.box(-.2,j+4.8,0,j+5.2,z+3.4,z+8,cp.WHITE,IVORY)
            for j in (9,27,41):
                a.box(13,j,19,j+.7,z+10.65,z+10.98,cp.WHITE,(202,184,138))
        a.portals(0,w,46,0,[(6,18)],cp.TILE,RED)
        a.solid(22,48,24,d-2,0,12,cp.TILE)
        a.portals(0,24,d-2,0,[(6,18)],cp.TIN,RED)
        a.portals(0,w,46,12,[],cp.TILE)
        a.slab(0,48,24,d,12,cp.TIN)
        a.solid(0,0,w,14,11.6,12,cp.PLANK,floor=True)
        a.slab(0,14,w-16,38,12,cp.PLANK)
        a.slab(w-2,14,w,38,12,cp.PLANK)
        a.slab(0,38,w,48,12,cp.PLANK)
        a.slab(0,0,w,48,24,cp.TIN)
        self.entry(a,RED)
        # The alley door can be seen from the kitchen, never from the front
        # step. The stair returns into the flat, with no second-storey exit.
        a.flight(w-16,w-2,14,1,0)
        a.solid(w-18,12,w-16,36,0,23,cp.TRIM)
        a.solid(w-16,34,w-2,36,0,10,cp.TILE)
        a.solid(w-16,12,w-2,14,12,15,cp.TRIM)
        a.marker(w-9,12,16,'2',RED)
        a.portals(2,18,30,0,[(8,18)],cp.TILE,RED)
        # Serve through a hatch onto the counter. A fighting retreat runs
        # between the booths and the counter and bends around the hatch.
        a.solid(18,30,w-18,32,0,3,cp.TILE)
        a.solid(18,30,w-18,32,7,12,cp.TILE)
        a.box(17.9,29.6,w-17.9,32.4,2.85,3.1,cp.WHITE,STEEL)
        # The end post screens the delivery entrance from the front step
        # while leaving a clear firing lane across the serving counter.
        a.solid(17,28,19,30,2.6,11,cp.WHITE,RED)
        for j in (4,18):
            couch(a,3,j,0,RED)
            couch(a,3,j+8,0,RED)
            a.solid(4,j+5,10,j+7,0,2,cp.WHITE,LINEN)
        counter(a,18,28,0,w-36,RED)
        a.solid(20,16,22,28,0,2.6,cp.WHITE,RED)
        a.box(19.8,15.8,22.2,28,2.6,2.9,cp.WHITE,IVORY)
        for j in (17,21,25):
            a.solid(17,j,19,j+2,0,1.4,cp.WHITE,STEEL)
            a.box(16.8,j-.2,19.2,j+2.2,1.4,1.75,cp.WHITE,RED)
        counter(a,2,33,0,6,STEEL)
        counter(a,18,33,0,w-36,STEEL)
        for x in range(19,w-19,3):
            a.box(x,33.2,x+2,34.8,2.86,3,cp.WHITE,STEEL)
        shelving(a,2,51,0,4,(LINEN,OAK,STEEL))
        a.box(4,d,20,d+3,10,11,cp.TIN)
        a.box(6,d-1,18,d+1,.02,.05,cp.STRIPE)
        # Private quarters have a bedroom, wardrobe and lounge, separated
        # from the restaurant's sightlines by a full-height partition.
        a.portals(2,w-18,18,12,[(12,22)],cp.PLANK)
        bed(a,4,5,12,False)
        a.solid(w-13,3,w-5,7,12,20,cp.PLANK)
        couch(a,4,26,12,TEAL)
        a.box(5,31,16,39,12.02,12.06,cp.WHITE,RED)
        counter(a,5,43,12,12,IVORY)
        a.box(2,1,w-2,2,23.8,25,cp.WHITE,RED)
        for x,y,z in [(21,9,0),(15,27,0),(15,39,0),(9,d-3,0),(9,d+3,0),
                      (w-9,9,0),(w-9,39,12),(15,27,12),(15,9,12),
                      (21,39,0),(21,39,12)]:
            a.anchors.append(a.point(x,y,z))
