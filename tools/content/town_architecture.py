"""Modular Cedar Heights architecture. Local +y points into the entrance."""
from collections import defaultdict
from math import dist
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

    def facade(self, x, y, z, material, trim):
        self.solid(x,y,x+12,y+2,z,z+11,material)
        for north in (True,False):
            face = y-.04 if north else y+2.04
            self.box(x+1,face-.04,x+11,face+.04,z+2.8,z+8.9,cp.WHITE,STEEL)
            for j in range(3):
                a=x+1.3+3.2*j
                t=face+(-.1 if north else .1)
                self.box(a,t-.03,a+2.95,t+.03,z+3.1,z+8.6,cp.WHITE,GLASS if j!=1 else (44,73,81))
            self.box(x+.8,face-.36,x+11.2,face+.36,z+2.5,z+2.9,cp.WHITE,trim)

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

    def building(self, d, floors, name):
        x = -d-36
        trim,material = {'CLINIC':(RED,cp.BRICK),'MARKET':(TEAL,cp.SIDING),'DEPOT':(AMBER,cp.BLOCK)}[name]
        self.ground(x,-18,x+36,18,cp.TILE,name.lower())
        for i in range(floors):
            z = 12*i
            self.slab(x,-18,x+36,18,z+12,cp.TRIM)
            for y in (-18,16):
                for a in (x,x+24):
                    self.facade(a,y,z,material,trim)
                self.box(x-.3,y-.3,x+36.3,y+2.3,z+10.6,z+11.95,cp.WHITE,trim)
            for a in (x,x+34):
                # Cross hall opens onto the bridge. The top landing has its
                # own west door, aligned with the return flight of stairs.
                for y in (-18,6):
                    if i==2 and a==x and y==-18:
                        continue
                    self.solid(a,y,a+2,y+12,z,z+11,material)
                    self.box(a-.1,y,a+2.1,y+12,z+8,z+8.5,cp.WHITE,trim)
            # Alternating reception counters leave the two central lanes open.
            side = x+4 if i%2==0 else x+24
            self.solid(side,8,side+8,10,z,z+2.6,cp.PLANK)
            self.box(side-.2,7.8,side+8.2,10.2,z+2.6,z+2.85,cp.WHITE,trim)
            self.box(x+12,-3,x+24,-2,z+10.7,z+10.95,cp.WHITE,(190,191,158))
            self.marker(x+9,15.7,z+3,str(i+1),trim)
            if i==1 and floors==3:
                self.marker(x+27,15.7,z+3,'>',STEEL)
                self.marker(x+18,27.9,z+1.7,'>',STEEL)
                self.marker(x+22,27.9,z+1.7,'3',trim)
            # Tall lockers leave both halls open, with no room to stand on top.
            self.solid(x+26,-16,x+32,-14,z,z+7,cp.TIN)
            for j in (26,28,30):
                self.box(x+j+.1,-14,x+j+1.9,-13.9,z+.3,z+6.8,cp.WHITE,trim)
                self.box(x+j+.6,-13.9,x+j+1.4,-13.8,z+5.9,z+6.15,cp.WHITE,STEEL)
            if i:
                for y in (-18,16):
                    if y==16 and i==1 and floors==3 or y==-18 and i==1:
                        continue  # door to a landing
                    self.solid(x+12,y,x+24,y+2,z,z+2.4,cp.TRIM)
        self.sign(x+18,-18.4,21.5,name)
        if name=='CLINIC':
            # Projecting pharmacy cross visible along the street.
            self.box(x+36,-17,x+41,-16.55,17,22,cp.WHITE,RED)
            for a,b,c,d in ((38,17.6,39,21.4),(36.6,19,40.4,20)):
                self.box(x+a,-17.1,x+c,-16.45,b,d,cp.WHITE,IVORY)
        self.landing(x+18,-42,0,1)
        if floors==3:
            self.slab(x-12,18,x+24,30,12)
            self.landing(x-6,18,12,-1)
            self.slab(x-12,-18,x,-6,24)
            # The rear landing is visible from the second-floor hall.
            self.solid(x-12,28,x+24,30,12,14.4,cp.TRIM)
            self.box(x-12,27.95,x+24,30,14.25,14.5,cp.WHITE,trim)
            for a,b in ((x-10,23),(x+20,23),(x-10,-15)):
                self.solid(a-1,b-1,a+1,b+1,0,11 if b>0 else 23,cp.BLOCK)
        self.box(x-.5,-18.5,x+36.5,18.5,floors*12,floors*12+.55,cp.TIN)

    def garage(self, d):
        x = d
        self.ground(x,-18,x+36,18,cp.ROAD,'garage')
        self.landing(x+18,-42,0,1)
        self.slab(x,-18,x+36,18,12)
        for a in (x+1,x+35):
            for y in (-17,-7,7,17):
                self.solid(a-1,y-1,a+1,y+1,0,11)
                self.box(a-1.05,y-1.05,a+1.05,y+1.05,2,4,cp.WHITE,AMBER)
        for z in (0,12):
            for a in (x+2,x+26):
                for b in (-16,-7,7,16):
                    self.box(a,b,a+8,b+.24,z+.025,z+.04,cp.WHITE,IVORY)
            for y in (-12,12):
                self.box(x+10,y-.18,x+26,y+.18,z+.03,z+.06,cp.WHITE,AMBER)
        # Open-sided garage, parking curbs, and a striped concrete parapet.
        for y in (-18,16):
            for a in (x,x+24):
                self.solid(a,y,a+12,y+2,12,14.4,cp.TRIM)
                self.box(a,y-.08,a+12,y+2.08,13.45,13.96,cp.WHITE,AMBER)
        for a in (x,x+34):
            for y in (-16,6):
                self.solid(a,y,a+2,y+10,12,14.4,cp.TRIM)
        self.sign(x+6,-18.3,14,'GARAGE',6)
        self.marker(x+30,-18.25,10,'P',TEAL)
        for a in (x+1,x+11):
            self.box(a-.25,-18.25,a+.25,-17.75,12,18,cp.WHITE,STEEL)
        self.box(x,-18.1,x+36,-17.9,10.9,11.7,cp.WHITE,TEAL)
        # A parked utility van on the street level. The terrain body is
        # climbable low cover, just like the trucks at Highway Gate.
        a,b,c,d = self.bounds(x+21,6,x+31,14)
        self.site.rect(a,b,c-a,d-b,cp.TIN,5,cp.COACH,ceiling=48)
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

    def bridge(self, d):
        self.slab(-d,-6,d,6,12,cp.TIN)
        a,b,c,e = self.bounds(-d,-6,d,6)
        self.site.buildings.append((a,b,c-a,e-b,'bridge'))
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

    def ground(self, x, y, u, v, material, use):
        a,b,c,d = self.bounds(x,y,u,v)
        self.site.rect(a,b,c-a,d-b,material,ceiling=48)
        self.site.buildings.append((a,b,c-a,d-b,use))

    def pair(self, cx, cy, turns, d, floors, name):
        self.place(cx,cy,turns)
        self.building(d,floors,name)
        self.garage(d)
        self.bridge(d)
        self.plans.append(dict(name=name, origin=[cx,cy], turns=turns, gap=d, floors=floors))

    def mesh(self):
        # Match the engine's interleaved vertex and material batch layout.
        batches, vertices = bytearray(),bytearray()
        for (x,y,tex), group in sorted(self.groups.items()):
            for i in range(0,len(group),8192*VERTEX.size):
                part = group[i:i+8192*VERTEX.size]
                batches.extend(pack('<3i3f',tex,len(vertices)//24,len(part)//24,x,y,88))
                vertices.extend(part)
        return pack('<2i',len(batches)//24,len(vertices)//24)+batches+vertices
