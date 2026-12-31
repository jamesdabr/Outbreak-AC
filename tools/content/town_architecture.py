"""Modular Blackwood architecture. Local +y points into the entrance."""
from collections import defaultdict
from math import ceil, dist, hypot
from struct import Struct, pack

from . import checkpoint as cp

# The fixed-function terrain shader multiplies vertex light by two.
STEEL = (38, 52, 56)
GLASS = (34, 63, 75)
IVORY = (147, 148, 133)
AMBER = (158, 98, 24)
TEAL = (26, 93, 98)
RED = (130, 46, 32)
VERTEX = Struct('<5f4B')


class Architecture:
    """Use one footprint for rendering, physics, sight and navigation."""
    def __init__(self, site):
        self.site = site
        self.hulls = []
        self.groups = defaultdict(bytearray)
        self.plans = []
        self.structures = []
        self.anchors = []
        self.aisles = []
        self.crossings = []
        self.ceiling = 48

    def place(self, x, y, turns):
        self.origin = x, y
        self.turns = turns

    def point(self, x, y, z=0):
        for _ in range(self.turns):
            x, y = -y, x
        return x+self.origin[0], y+self.origin[1], z

    def bounds(self, x, y, u, v):
        a, b, _ = self.point(x, y)
        c, d, _ = self.point(u, v)
        return min(a,c), min(b,d), max(a,c), max(b,d)

    def face(self, corners, tex, light, fit=False):
        group = self.groups[self.origin[0], self.origin[1], tex]
        sx = 1 if fit else dist(corners[0], corners[1])/8
        sy = 1 if fit else dist(corners[1], corners[2])/8
        for p, (u,v) in zip(corners, ((0,0),(sx,0),(sx,sy),(0,sy))):
            group.extend(VERTEX.pack(u,v,*self.point(*p),*light,255))

    def box(self, x, y, u, v, z, h, tex=cp.WHITE, light=IVORY):
        # Decorative trim has no independent collision.
        def shade(k):
            return tuple(round(c*k) for c in light)
        self.face(((x,y,h),(u,y,h),(u,v,h),(x,v,h)),tex,light)
        if z > 0:
            self.face(((x,y,z),(u,y,z),(u,v,z),(x,v,z)),tex,shade(.48))
        for a,b,c,d,k in ((u,y,x,y,.88),(x,v,u,v,.72),(x,y,x,v,.64),(u,v,u,y,.81)):
            self.face(((a,b,h),(c,d,h),(c,d,z),(a,b,z)),tex,shade(k))

    def solid(self, x, y, u, v, z, h, tex=cp.CONCRETE, light=IVORY, *, floor=False):
        a,b,c,d = self.bounds(x,y,u,v)
        assert (a+c)%2 == (b+d)%2 == 0 and a<c and b<d and z<h
        i,j = (a+c)//2,(b+d)//2
        assert self.site.cells[j][i][1] == 0
        # AC CLIP uses tenths for elevation, fifths for half-extents and height.
        self.site.entity(i,j,0,15,round(z*10),(c-a)*5//2,(d-b)*5//2,round((h-z)*5))
        self.hulls.append((a,b,c,d,z,h,floor))
        self.box(x,y,u,v,z,h,tex,light)

    def slab(self, x, y, u, v, h, tex=cp.CONCRETE):
        self.solid(x,y,u,v,h-1,h,tex,floor=True)

    def streetlight(self, x, y):
        self.place(x,y,0)
        self.solid(-1,-1,1,1,0,2,cp.TRIM)
        self.box(-.32,-.32,.32,.32,2,14,cp.WHITE,STEEL)
        self.box(-.35,-.35,.35,.35,3.5,4.3,cp.WHITE,AMBER)
        self.box(-.32,-.3,.32,3.6,13.5,14,cp.WHITE,STEEL)
        self.box(-.73,2,.73,4,13.3,13.6,cp.WHITE,(211,188,117))
        self.site.light(x,y+3,12,19,(68,56,37))

    def sign(self, x, y, z, name, r=8):
        # North-facing shop name, read from the approach to the stairs.
        self.box(x-r,y-.21,x+r,y,z,z+4,cp.WHITE,STEEL)
        self.face(((x+r,y-.23,z+4),(x-r,y-.23,z+4),(x-r,y-.23,z),(x+r,y-.23,z)),
                  cp.SHOP+cp.SHOPS.index(name), (161,161,152), True)

    def landing(self, x, y, z, direction):
        for i in range(12):
            a = y+direction*i*2
            b = a+direction*2
            self.slab(x-6,min(a,b),x+6,max(a,b),z+i+1,cp.TRIM)
            self.box(x-6,a-.11,x+6,a+.11,z+i+.86,z+i+1.02,cp.WHITE,AMBER)
        # Steel stair stringers, thin enough to leave the full climbing lanes.
        for side in (-6,6):
            a=x+side
            self.face(((a,y,z+1),(a,y+24*direction,z+13),(a,y+24*direction,z+11),(a,y,z-1)),
                      cp.WHITE,STEEL)
            for i in (1,6,11):
                b = y+direction*i*2
                self.box(a-.15,b-.15,a+.15,b+.15,z+i,z+i+4,cp.WHITE,STEEL)
            self.face(((a,y,z+3.6),(a,y+direction*24,z+15.6),
                       (a,y+direction*24,z+15.15),(a,y,z+3.15)),cp.WHITE,AMBER)
            self.solid(a-1,y+direction*18-1,a+1,y+direction*18+1,0,z+8,cp.TIN,STEEL)

    def flight(self, left, right, start, direction, z, material=cp.TRIM, *, ramp=False):
        """Twelve full risers, with the same tread profile for feet and routing."""
        for i in range(12):
            y = start + direction*2*i
            end = y + direction*2
            self.solid(left,min(y,end),right,max(y,end),z+i,z+i+1,material,floor=True)
            if not ramp:
                self.box(left,y-.06,right,y+.06,z+i+.82,z+i+1.02,cp.WHITE,AMBER)
        if ramp:
            # Span the tread noses with an asphalt wearing surface. Two strips
            # of paint on the incline lead into the turn on the next deck.
            for l,r,tex,color,bias in ((left,right,material,IVORY,0),
                                       (left+1,left+1.5,cp.WHITE,AMBER,.035),
                                       (right-1.5,right-1,cp.WHITE,AMBER,.035)):
                h = z+1+bias
                y = start+22*direction
                self.face(((l,start,h),(r,start,h),(r,y,h+11),(l,y,h+11)),tex,color)

    def portals(self, x, end, y, z, gaps, material, trim=IVORY):
        """A wall along X, with fully supported openings for the named landings."""
        for left,right in gaps:
            assert x<=left<right<=end
            if left>x:
                self.solid(x,y,left,y+2,z,z+12,material)
            self.solid(left,y,right,y+2,z+10,z+12,cp.WHITE,trim)
            x = right
        if x<end:
            self.solid(x,y,end,y+2,z,z+12,material)

    def window(self, x, y, z, trim, wide, interior=False):
        # Panel faces avoid hidden box geometry on the flat window panes.
        side = -1 if y<0 or interior else 1
        def panel(lo,hi,b,t,offset,color):
            v=y+side*offset
            self.face(((hi,v,t),(lo,v,t),(lo,v,b),(hi,v,b)),cp.WHITE,color)
        panel(x,x+10,z+2.8,z+9,0,STEEL)
        n = 3 if wide else 2
        for i in range(n):
            lo=x+.28+i*9.7/n
            panel(lo,lo+9.7/n-.27,z+3.1,z+8.7,.05,GLASS if i%2 else (43,73,82))
        panel(x,x+10,z+7.1,z+7.35,.09,STEEL)
        self.box(x-.2,y-.4,x+10.2,y+.4,z+2.5,z+2.9,cp.WHITE,trim)

    def marker(self, x, y, z, symbol, color):
        """North-facing enamel floor numbers, parking signs and stair arrows."""
        rows = {'1':'26227','2':'71747','3':'71717','P':'75744','>':'42124'}
        self.box(x-1.7,y-.12,x+1.7,y,z,z+5,cp.WHITE,color)
        for row,bits in enumerate(rows[symbol]):
            for col in range(3):
                if int(bits) & (4>>col):
                    a,b = x+1.2-.8*col,z+4.5-.8*row
                    self.face(((a,y-.14,b),(a-.8,y-.14,b),(a-.8,y-.14,b-.8),(a,y-.14,b-.8)),
                              cp.WHITE,(168,166,146))

    def garage(self, d, width, repair=False):
        x = d
        end = x+width+(24 if repair else 0)
        back = 36 if repair else 18
        self.ground(x,-18,end,back,cp.ROAD,'garage')
        doors = [(x+18,-18,x+18,-12),(x,0,x+6,0)]
        if repair:
            doors.append((end-18,36,end-18,30))
        self.outline([(x,-18),(end,-18),(end,back),(x,back)],doors)
        self.landing(x+18,-42,0,1)
        self.slab(x,-18,x+width,18,12)
        for a in (x+1,x+width-1):
            for y in (-17,-7,7,17):
                self.solid(a-1,y-1,a+1,y+1,0,11)
                self.box(a-1.05,y-1.05,a+1.05,y+1.05,2,4,cp.WHITE,AMBER)
        for z in (0,12):
            for a in (x+2,x+width-10):
                for b in (-16,-7,7,16):
                    self.box(a,b,a+8,b+.24,z+.025,z+.04,cp.WHITE,IVORY)
            for y in (-12,12):
                self.box(x+10,y-.18,x+width-10,y+.18,z+.03,z+.06,cp.WHITE,AMBER)
        # Open-sided garage, parking curbs, and a striped concrete parapet.
        for y in ((-18,) if repair else (-18,16)):
            for a in (x,x+24):
                end = x+12 if a==x else x+width
                self.solid(a,y,end,y+2,12,14.4,cp.TRIM)
                self.box(a,y-.08,end,y+2.08,13.45,13.96,cp.WHITE,AMBER)
        for a in (x,x+width-2):
            for y in ((6,) if repair and a!=x else (-16,6)):
                self.solid(a,y,a+2,y+10,12,14.4,cp.TRIM)
        # The bridge and front stairs are the only breaks in the roof curbs.
        self.solid(x+width-2,-6,x+width,6,12,14.4,cp.TRIM)
        if repair:
            self.parking_decks(x,width)
        else:
            self.solid(x+12,16,x+24,18,12,14.4,cp.TRIM)
        self.sign(x+6,-18.3,14,'GARAGE',6)
        self.marker(x+30,-18.25,10,'P',TEAL)
        for a in (x+1,x+11):
            self.box(a-.25,-18.25,a+.25,-17.75,12,18,cp.WHITE,STEEL)
        self.box(x,-18.1,x+width,-17.9,10.9,11.7,cp.WHITE,TEAL)
        # A parked utility van on the street level. The terrain body is
        # climbable low cover, just like the trucks at Highway Gate.
        if repair:
            # Two hydraulic lifts flank the through lane. The uprights run
            # to the ceiling, with low runways the infected can step over.
            for i in (x+9,x+width-9):
                for side in (-1,1):
                    j=i+side*5
                    self.solid(j-1,-1,j+1,1,0,11,cp.WHITE,RED)
                    self.box(j-1.1,-1.1,j+1.1,1.1,4,5,cp.STRIPE)
                    k=i+side*3
                    self.solid(k-1,-10,k+1,10,0,1,cp.TIN,STEEL)
                self.box(i-6,-1,i+6,1,9.7,11,cp.WHITE,RED)
                self.box(i-3,-.6,i+3,.6,9.55,9.7,cp.WHITE,(202,181,138))
        else:
            a,b,c,d = self.bounds(x+21,6,x+31,14)
            self.site.rect(a,b,c-a,d-b,cp.TIN,5,cp.COACH,ceiling=self.ceiling)
        # Low, narrow maintenance cart on the open deck. Either side is
        # within Walker reach, even with a survivor standing on the roof.
        a = x+6
        self.solid(a-1,8,a+1,14,12,14,cp.WHITE,TEAL)
        self.solid(a-1,9,a+1,13,14,15.4,cp.WHITE,GLASS)
        self.box(a-1.2,8.9,a+1.2,13.1,15.25,15.4,cp.WHITE,IVORY)
        for side in (-1,1):
            i=a+side
            for j in (9,13):
                self.box(i-.18,j-.6,i+.18,j+.6,12,13.15,cp.WHITE,(23,25,28))
            self.box(a+side*.6-.22,7.85,a+side*.6+.22,8,13.1,13.55,cp.WHITE,IVORY)

    def parking_decks(self,x,width):
        """Motor Works. A two-leg vehicle ramp, independent stairs and an open roof."""
        u=x+width
        self.slab(x,18,u,36,12)
        self.slab(u,-18,u+24,0,12)
        self.flight(u,u+12,24,-1,0,cp.ROAD,ramp=True)
        self.flight(u+12,u+24,0,1,12,cp.ROAD,ramp=True)
        # Separate the two pitches and close off the low space beneath them.
        self.solid(u+11,0,u+13,24,0,24,cp.TRIM)
        self.solid(u+12,0,u+24,24,0,12,cp.CONCRETE)
        for i in range(1,12):
            self.solid(u,22-2*i,u+12,24-2*i,0,i)
            self.solid(u+12,2*i,u+24,2*i+2,12,12+i)
        self.solid(u,-18,u+24,-16,12,15,cp.TRIM)
        self.solid(u+22,-16,u+24,0,12,15,cp.TRIM)
        self.solid(u+22,0,u+24,24,12,26,cp.TRIM)
        self.solid(x,16,x+2,36,12,15,cp.TRIM)
        self.solid(x+width-2,16,u,36,12,15,cp.TRIM)
        self.solid(x+2,34,u-2,36,12,15,cp.TRIM)
        # The concrete stair core blocks the view between the bridge and
        # the turning apron. Step off the bridge to cover the roof stair.
        self.solid(x+22,-6,x+24,18,12,23,cp.TRIM)
        self.flight(x+24,x+36,-6,1,12)
        self.solid(x+24,14,x+36,16,12,22,cp.TRIM)
        self.solid(x,-18,u,-6,23.6,24,cp.CONCRETE,floor=True)
        self.slab(x,-6,x+24,18,24)
        if width>36:
            self.slab(x+36,-6,u,18,24)
        self.slab(x,18,u,36,24)
        self.slab(u,24,u+24,36,24)
        # Continue the outer columns through the middle deck. Keep them
        # on the curbs, away from the bridge, stairs and turning apron.
        for l,t in ((x,-18),(u-2,-18),(x,16),(x,34),(u-2,34)):
            self.solid(l,t,l+2,t+2,12,24,cp.CONCRETE)
            self.box(l-.05,t-.05,l+2.05,t+2.05,15,17,cp.STRIPE)
        self.solid(x+22,-6,x+24,18,24,30,cp.TRIM)
        self.solid(x+24,-8,x+36,-6,24,27,cp.TRIM)
        for l,t,r,b in ((x,-18,x+2,36),(x+2,-18,u-2,-16),(u-2,-18,u,24),
                        (u,24,u+12,26),(u+22,24,u+24,36),(x+2,34,u+22,36)):
            self.solid(l,t,r,b,24,26.4,cp.TRIM)
            self.box(l,t,r,b,26.18,26.52,cp.WHITE,AMBER)
        for h in (12,24):
            self.marker(x+15,33.95,h+.3,str(h//12+1),TEAL)
            for j in (4,12,20,28):
                self.box(x+j,23,x+j+.3,33,h+.02,h+.05,cp.WHITE,IVORY)
        for j in (20,32):
            for l in (x+1,u-1):
                self.solid(l-1,j-1,l+1,j+1,0,11,cp.TRIM)
                self.box(l-1.08,j-1.08,l+1.08,j+1.08,3,5,cp.STRIPE)
        # Both the middle landing and the exposed roof are valid targets.
        for p in [(u+3,27,0),(u+3,-9,12),(u+15,-9,12),(u+15,27,24),
                  (x+27,-9,12),(x+27,21,24),(x+15,3,24)]:
            self.anchors.append(self.point(*p))

    def bridge(self, d):
        self.slab(-d,-6,d,6,12,cp.TIN)
        a,b,c,e = self.bounds(-d,-6,d,6)
        self.site.buildings.append((a,b,c-a,e-b,'bridge'))
        self.outline([(-d,-6),(d,-6),(d,6),(-d,6)])
        for side in (-1,1):
            y=side*6
            self.solid(-d,y-1,d,y+1,12,14.4,cp.TIN,STEEL)
            self.box(-d,y-1.05,d,y+1.05,14.25,14.55,cp.WHITE,AMBER)
            self.box(-d,y-.45,d,y+.45,10.5,11.91,cp.WHITE,TEAL)
            # Triangulated steel girders stay outside the usable deck.
            for a in range(-d,d,6):
                high = 16 if (a+d)%12 else 11
                low = 27-high
                self.face(((a,y+side*1.08,high),(a+6,y+side*1.08,low),
                           (a+6,y+side*1.08,low-.56),(a,y+side*1.08,high-.56)),cp.WHITE,STEEL)
            for a in range(-d,d+1,12):
                self.box(a-.23,y+side*1.1-.25,a+.23,y+side*1.1+.25,11,16,cp.WHITE,STEEL)
        for x in range(-d,d,6):
            self.box(x,-.16,x+3,.16,12.02,12.04,cp.WHITE,AMBER)

    def outline(self, polygon, doors=()):
        """Draw the actual street footprint and entrances on the tactical map."""
        self.site.outlines[self.site.buildings[-1]] = (
            [self.point(x,y)[:2] for x,y in polygon],
            [(self.point(x,y)[:2],self.point(u,v)[:2]) for x,y,u,v in doors])

    def ground(self, x, y, u, v, material, use):
        a,b,c,d = self.bounds(x,y,u,v)
        self.site.rect(a,b,c-a,d-b,material,ceiling=self.ceiling)
        self.site.buildings.append((a,b,c-a,d-b,use))

    def pair(self, cx, cy, turns, d, building, garage_width):
        self.place(cx,cy,turns)
        self.garage(d, garage_width, building.kind=='dispatch')
        self.bridge(d)
        x,y,_ = self.point(-d-building.width,-24)
        self.place(x,y,turns)
        building.emit(self, linked=True)
        self.plans.append(dict(name=building.kind.upper(), origin=[cx,cy], turns=turns,
                               gap=d, floors=len(building.levels), width=building.width,
                               garage=garage_width))

    def mesh(self):
        # Match the engine's interleaved vertex and material batch layout.
        batches, vertices = bytearray(),bytearray()
        for (x,y,tex), group in sorted(self.groups.items()):
            for i in range(0,len(group),8192*VERTEX.size):
                part = group[i:i+8192*VERTEX.size]
                # Long wings and ramp decks can extend beyond the old
                # fixed fog radius. Bound the actual batch in world space.
                radius = ceil(max(hypot(u-x,v-y) for _,_,u,v,*_ in VERTEX.iter_unpack(part)))
                batches.extend(pack('<3i3f',tex,len(vertices)//24,len(part)//24,x,y,radius))
                vertices.extend(part)
        return pack('<2i',len(batches)//24,len(vertices)//24)+batches+vertices
