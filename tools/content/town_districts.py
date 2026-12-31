"""Seeded infill between Blackwood's mission sites, arterial roads and spawn pads."""
from random import Random

from . import checkpoint as cp
from .town_architecture import AMBER
from .town_buildings import plan
from .town_details import approaches, yards
from .town_halls import hall
from .town_places import ridge, terminals, woods
from .town_streets import homes, neighborhoods


class Districts:
    def __init__(self, architecture, seed, density):
        self.a = architecture
        self.site = architecture.site
        self.seed = seed
        self.density = density
        self.drops = {}

    def stream(self, name):
        # An optional lot must never redraw the starter building or streets.
        return Random(f'{self.seed}/{name}')

    def clear(self,x,y,u,v,surface):
        """Grade a parcel before building. Remove old foliage, prop masks and lights."""
        def keep(i,j):
            return not (x<=i<u and y<=j<v)
        site = self.site
        site.rect(x,y,u-x,v-y,surface)
        site.trees = [p for p in site.trees if keep(*p)]
        site.blocked = {p for p in site.blocked if keep(*p)}
        def retain(raw):
            i,j,_,_,kind,*_ = cp.ENTITY.unpack(raw)
            return kind not in (1,10) or keep(i,j)
        site.entities = list(filter(retain,site.entities))

    def lane(self, path, material=cp.DIRT, width=10):
        r = width//2
        for (x,y),(u,v) in zip(path,path[1:]):
            assert x==u or y==v
            self.clear(min(x,u)-r,min(y,v)-r,max(x,u)+r,max(y,v)+r,material)

    def parcel(self, x,y,turns, bounds, material=cp.CONCRETE):
        a = self.a
        assert x%6==5 and y%6==3
        a.place(x,y,turns)
        l,t,r,b = a.bounds(*bounds)
        for i,j,w,h,use in self.site.buildings:
            if l<i+w and r>i and t<j+h and b>j:
                raise ValueError(f'New parcel {l,t,r,b} overlaps {use} at {i,j}')
        self.clear(l,t,r,b,material)

    def shed(self, use, x,y, w,d, turns=0, surface=cp.CONCRETE):
        self.parcel(x,y,turns,(-5,-6,w+5,d+6),surface)
        hall(self.a,use,w,d)

    def block(self, kind,x,y,turns,widths,roll,depths=(48,54),extensions=(0,)):
        rng = self.stream(kind)
        b = plan(rng,kind,rng.choice(widths),rng.choice(depths),
                 extension=self.stream(kind+'-wing').choice(extensions))
        # The diner has a rear delivery door. Grade the apron through to
        # the service road instead of leaving a strip of the original ridge.
        rear = 942-y if kind=='diner' else b.depth+b.extension+(12 if b.extension else 3)
        self.parcel(x,y,turns,(-3,-12,b.width+3,rear))
        b.emit(self.a)
        self.drops[roll] = self.a.point(21,39,12)

    def house(self,cx,y,key):
        assert cx%6==2
        rng = self.stream(key)
        w,d = rng.choice((30,36,40)),rng.choice((32,38))
        x = cx-w//2
        self.clear(x-3,y-4,x+w+3,y+d+10,cp.DIRT)
        self.site.building(cx,y,w,d,rng.choice((cp.BRICK,cp.SIDING,cp.PLANK)),'house',clearance=10)
        for j in range(y-y%6,y+d+6,6):
            self.a.anchors.append((cx,j,0))

    def motor(self):
        rng = self.stream('motor')
        a = self.a
        w,gap = rng.choice((54,60)),rng.choice((12,18))
        depot = plan(rng,'dispatch',w)
        # The service street passes beneath an overhead walk linking the
        # dispatch office to a lift bay. A second stair faces the motor pool.
        x,y = 851-w-gap,801
        self.lane([(x,880),(x,735),(880,735)],cp.ROAD,14)
        self.lane([(704,855),(880,855)],cp.CONCRETE,12)
        if rng.randrange(2):
            self.lane([(704,735),(x,735)],cp.ROAD,14)
        else:
            self.lane([(x,735),(x,704)],cp.ROAD,14)
        a.place(x,y,2)
        garage = rng.choice((36,42))
        self.parcel(x,y,2,(-w-gap-4,-54,garage+gap+28,40),cp.ROAD)
        a.ceiling = 48
        a.pair(x,y,2,gap,depot,garage)
        a.ceiling = 32
        a.place(x,y,2)
        self.drops[920,798] = a.point(-gap-15,3,12)
        self.drops[926,916] = a.point(gap+15,3,12)
        if self.density>=2:
            self.shed('freight',797,747,rng.choice((36,48)),18)
            self.shed('freight',719,891,48,48)
        if self.density>=3:
            self.shed('freight',905,639,48,36)
            for j in (698,756):
                self.lane([(880,j),(932,j)])
            self.house(932,704,'foreman')

        # Freight Road keeps its public depot, mission terminal, cache and
        # staggered container lanes. Cut two ways through the bonded yard.
        for j in (468,546):
            self.lane([(848,j),(942,j)],cp.CONCRETE,10)
        self.lane([(942,412),(942,612)],cp.ROAD,12)
        self.shed('freight',893,405,rng.choice((36,48)),36)
        if self.density>=2:
            self.shed('freight',941,519,36,48,1)

    def rural(self):
        rng = self.stream('dairy')
        a = self.a
        y = rng.choice((747,753))
        w = rng.choice((48,54))
        self.lane([(144,y-12),(294,y-12),(294,880)],width=12)
        self.lane([(144,816),(294,816)])
        if rng.randrange(2):
            self.lane([(294,y-12),(294,704)])
        else:
            self.lane([(144,888),(266,888),(266,937)])
        # A service stair reaches the outside edge of the hayloft. The
        # internal stair and this one both connect to the same crosswalk.
        self.parcel(191,y,0,(-6,-18,w+30,54),cp.DIRT)
        plan(rng,'hayloft',w).emit(a,linked=True)
        a.landing(w+18,-6,0,1)
        a.slab(w,18,w+24,30,12,cp.PLANK)
        for x,j,u,v in ((w,18,w+12,20),(w,28,w+24,30),(w+22,18,w+24,28)):
            a.solid(x,j,u,v,12,15,cp.PLANK)
            a.box(x,j,u,v,14.6,15.1,cp.WHITE,AMBER)
        for p in ((w+15,-9,0),(w+15,21,12),(w-3,21,12)):
            a.anchors.append(a.point(*p))
        self.drops[104,778] = a.point(33,21,12)
        self.shed('milking',203,837,rng.choice((36,48)),30,surface=cp.DIRT)
        if self.density>=2:
            self.house(296,900,'dairy-house')
            self.shed('sawmill',191,639,36,30,surface=cp.DIRT)
        if self.density>=3:
            self.shed('milking',77,639,36,36,surface=cp.DIRT)
        # Pine Trail retains a long, wooded approach on the west side.
        x = rng.choice((104,116))
        self.lane([(176,444),(x,444),(x,564),(176,564)],width=8)
        self.lane([(137,444),(137,564)],width=14)
        self.lane([(137,501),(176,501)],width=12)
        self.shed('sawmill',119,477,36,48,surface=cp.DIRT)
        if self.density>=2:
            self.house(116,367,'lumber-camp')
        if self.density>=3:
            self.shed('sawmill',65,573,36,36,surface=cp.DIRT)
        # Covered porch on the existing ranger lodge, clear of its center door.
        self.clear(187,439,225,452,cp.PLANK)
        a.place(206,440,0)
        a.solid(-18,0,18,12,11,12,cp.SHINGLE)
        for i in (-17,17):
            a.solid(i-1,9,i+1,11,0,11,cp.PLANK)

    def north(self):
        rng = self.stream('orchard')
        x = rng.choice((788,794))
        self.lane([(x,144),(x,288),(880,288)])
        self.lane([(704,186),(880,186)])
        if rng.randrange(2):
            self.lane([(704,288),(x,288)])
        else:
            self.lane([(x,288),(x,320)])
        # Keep the back wall south of the independent spawn at (734,72).
        self.block('farmhouse',785,141,2,(48,54),(920,92),(48,60))
        self.shed('packing',725,207,rng.choice((48,60)),48,surface=cp.DIRT)
        if self.density>=2:
            self.shed('coldstore',815,225,36,36)
            for j in (266,326):
                self.lane([(880,j),(938,j)])
            self.house(938,274,'grower')
        if self.density>=3:
            self.shed('packing',899,351,48,36,surface=cp.DIRT)
            self.house(836,350,'orchard-house')

        # The old gym was cut in half at the Cedar Heights boundary. Rebuild
        # it with a full court and north/south portals beside the school.
        self.clear(371,181,408,256,cp.CONCRETE)
        self.a.place(371,189,0)
        hall(self.a,'gym',36,48)
        self.lane([(386,162),(386,180)],cp.CONCRETE)
        self.lane([(386,246),(386,274)],cp.CONCRETE)
        self.lane([(388,162),(388,57),(481,57),(481,162)],cp.CONCRETE)
        self.block('school',473,147,2,(60,66),(440,196),(48,),(24,30))
        self.lane([(526,162),(526,57),(622,57),(622,162)],cp.CONCRETE)
        self.block('hospital',611,147,2,(72,78),(578,234),(48,),(24,30))
        if self.density>=2:
            self.lane([(652,162),(652,81),(622,81)],cp.CONCRETE,12)
            self.shed('triage',635,93,36,48)
        if self.density>=3:
            for i,end,key in ((416,452,'north-west'),(614,574,'north-east')):
                self.lane([(i,320),(i,400),(end,400)],cp.CONCRETE,12)
                self.house(i,350,key)

    def market(self):
        rng = self.stream('square')
        y = rng.choice((861,867))
        self.lane([(397,842),(397,936),(490,936),(490,842)],cp.ROAD)
        self.lane([(578,842),(578,936),(640,936),(640,842)],cp.CONCRETE)
        self.lane([(490,912),(512,912)],cp.ROAD)
        self.block('diner',413,y-6,0,(42,48),(452,760),(60,66))
        self.block('shopflat',581,y,0,(48,54),(650,788),(54,60))
        if self.density>=2:
            self.shed('arcade',641,867,36,48)
            self.lane([(358,842),(358,876),(397,876)],cp.CONCRETE,12)
            self.shed('arcade',347,885,36,48)
        # Linked service courts, with the original houses' rear doors intact.
        for x in (356,554):
            self.lane([(x,676),(x+114,676)],cp.CONCRETE,12)
            self.lane([(x+44,676),(x+44,704)],cp.CONCRETE)
        if self.density>=3:
            self.shed('arcade',389,615,48,48)
            self.shed('arcade',587,615,48,48)

    def exits(self):
        # Bypass the highway queue through an inspection bay. Keep the
        # roadside crates and the gantry's four-unit boarding space intact.
        self.lane([(456,558),(456,450),(485,450)],cp.DIRT,8)
        self.shed('inspection',443,525,24,12)
        # The existing ambulances flank the landing pad. Add a through
        # hangar on the western approach, outside the landing lights.
        self.shed('hangar',227,477,36,48)
        # Flush car floors replace a pair of solid coaches. Leave the
        # platform and both of the original through tracks in place.
        self.lane([(635,534),(709,534)],cp.CONCRETE,8)
        for x,y in ((641,477),(725,513)):
            self.shed('boxcar',x,y,24,12)

    def build(self):
        self.a.ceiling = 32
        self.motor()
        self.rural()
        self.north()
        self.market()
        homes(self)
        neighborhoods(self)
        yards(self)
        self.exits()
        approaches(self)
        ridge(self)
        woods(self)
        terminals(self)
        return self.drops
