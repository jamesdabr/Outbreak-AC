"""Street-level cover, working yards and approaches to the three pickups."""
from . import checkpoint as cp
from .town_architecture import AMBER, GLASS, IVORY, RED, STEEL, TEAL


def fence(d,x,y,length,turn=0,metal=False):
    """Short solid runs. The gaps between them are the actual walking routes."""
    a = d.a
    a.place(x,y,turn)
    d.clear(*a.bounds(0,0,length,2),cp.DIRT)
    tex = cp.TIN if metal else cp.PLANK
    a.solid(0,0,length,2,0,3,tex)
    for i in range(0,length,6):
        a.box(i-.12,-.16,i+.6,2.16,0,4.5,tex)
    a.box(0,-.13,length,2.13,2.75,3.13,cp.WHITE,STEEL if metal else IVORY)


def shelter(d,x,y,turn=0,paint=TEAL):
    """A full-height back screen and two open ends with an offset bench."""
    a = d.a
    a.place(x,y,turn)
    d.clear(*a.bounds(0,0,24,12),cp.CONCRETE)
    a.solid(0,0,24,2,0,11,cp.TIN,STEEL)
    for i in (0,22):
        a.solid(i,10,i+2,12,0,11,cp.TRIM)
        a.box(i-.06,9.93,i+2.06,12.07,3,5,cp.WHITE,paint)
    a.solid(0,0,24,12,11,12,cp.TIN)
    a.box(-.4,-.4,24.4,12.4,11.65,12.35,cp.WHITE,paint)
    a.box(2,2,22,2.16,3,9.5,cp.WHITE,GLASS)
    for i in (2,9,16):
        a.box(i,2.16,i+.3,2.28,3,9.5,cp.WHITE,IVORY)
    a.solid(3,2,15,4,0,1,cp.PLANK)
    a.box(16,2.25,21,2.4,4,8,cp.WHITE,IVORY)
    for j in range(4):
        a.box(16.5,2.4,20-j%2,2.5,4.8+j*.75,5+j*.75,cp.WHITE,paint)


def yards(d):
    s = d.site
    rng = d.stream('yards')
    # Stagger the garden walls, so someone retreating past the front of a
    # walk-up can dodge into a side lane instead of running the whole block.
    for x,y,length in ((68,252,12),(111,253,18),(171,259,12),(197,258,12),
                       (74,124,18),(109,124,12),(177,121,18)):
        fence(d,x,y,length)
    for x in (133,199):
        d.clear(x-3,261,x+3,267,cp.CONCRETE)
        s.rect(x-3,261,6,6,cp.CRATE,4)
    # Long harvest rows stay open along their axis. Cross the yard through
    # gaps between loaded pallets and the orchard's timber windbreaks.
    for x,y in ((710,177),(834,198),(853,275),(890,250)):
        fence(d,x,y,24)
        for i in (0,8,16):
            d.clear(x+i,y+2,x+i+6,y+8,cp.DIRT)
            s.rect(x+i,y+2,6,6,cp.CRATE,rng.choice((3,4,5)))
    for x in (706,768,850,890):
        fence(d,x,298,18)
    # Cattle runs open at alternate ends. Keep the porch and the hayloft's
    # exterior stair on separate flanks of the fence.
    for x,y,length in ((152,728,24),(176,759,36),(181,813,24),
                       (260,827,30),(276,850,24),(132,745,24)):
        fence(d,x,y,length,1)
    for x in (159,198,237):
        fence(d,x,709,24)
    for x,y in ((152,788),(264,801),(246,868)):
        d.clear(x,y,x+10,y+6,cp.DIRT)
        s.rect(x,y,10,6,cp.HAY,4)
    # Break up the outer trail with covered log racks and a sawmill bypass.
    d.lane([(116,564),(116,590),(166,590),(166,622)],width=8)
    for x,y in ((128,554),(124,451),(164,581)):
        d.clear(x,y,x+18,y+8,cp.DIRT)
        for j in range(0,8,3):
            s.rect(x,y+j,18,2,cp.PLANK,4 if j==3 else 3)
    # Break the long line between the school and the orchard. Keep the bus
    # far enough from the cache that both sides can contest it on foot.
    shelter(d,474,251,paint=AMBER)
    shelter(d,568,281,2)
    for x,y in ((380,165),(449,166),(577,163)):
        fence(d,x,y,18,metal=True)
    # Highway houses share a service yard, with different gaps either side.
    for y in (340,603):
        for x in (365,390,536,627,651):
            fence(d,x,y,18)
    # Produce stalls and a delivery vehicle guard different market lanes.
    shelter(d,476,726,paint=RED)
    shelter(d,677,853,2,AMBER)
    for x,y in ((398,743),(563,727),(614,817),(468,879)):
        d.clear(x,y,x+8,y+12,cp.CONCRETE)
        for j in (0,7):
            s.rect(x,y+j,8,5,cp.CRATE,4)
    # Freight and Motor Works share marked loading aprons. The staggered
    # screens sit between cross-aisles, outside the public supply point.
    for x,y in ((868,411),(777,476),(882,496),(854,588),(858,720),(856,822)):
        fence(d,x,y,18,1,metal=True)
    for x,y in ((849,761),(715,869),(892,625)):
        d.clear(x,y,x+26,y+14,cp.ROAD)
        for i in range(0,27,8):
            s.rect(x+i,y,1,12,cp.YELLOW)
        s.rect(x+2,y+2,6,10,cp.FREIGHT,6)


def approaches(d):
    """Preserve the four-unit boarding areas and let the scenery define the lanes."""
    s = d.site
    # A. The inspection shed and the queue have independent choices of cover.
    # Bend around the cabin before emerging at the west truck's blind side.
    d.lane([(455,516),(446,516),(446,454),(480,454)],cp.CONCRETE,8)
    shelter(d,486,505,1,AMBER)
    fence(d,548,448,18,metal=True)
    # B. Offset the screen from the hangar mouth. Leave the medical cabins,
    # ambulance lane and the painted western edge of the pad open.
    fence(d,266,494,12,metal=True)
    fence(d,279,508,12,1,metal=True)
    fence(d,302,538,18,metal=True)
    # C. Reopen the western track between the coaches, with a marked surface
    # and a separate passenger shelter beyond the crossing. A crowd can turn
    # onto the platform here without passing through the boarding point.
    d.lane([(666,537),(666,506)],cp.CONCRETE,12)
    for y in (516,523):
        s.rect(660,y,12,1,cp.TIN)
    for x in (660,670):
        for y in (510,526):
            s.rect(x,y,2,4,cp.YELLOW)
    shelter(d,692,566,2,RED)
    signals(d.a)


def signals(a):
    """Put each landmark above existing cover, away from the boarding lanes."""
    # A. Raised striped gate and paired amber lamps on the inspection booth.
    a.place(465,526,0)
    a.box(-1,-1,1,1,10,14,cp.TIN,STEEL)
    for i in range(6):
        a.box(-.55,-.5,.55,.5,14+i*2,16+i*2,cp.WHITE,RED if i%2 else IVORY)
    for x in (-20,-2):
        a.box(x,-1,x+2,1,12,12.5,cp.WHITE,STEEL)
        a.box(x+.25,-.75,x+1.75,.75,12.5,13.6,cp.WHITE,(220,137,42))
    # B. Tapered windsock on the hangar roof. Its fabric sags towards the tip.
    a.place(260,481,0)
    a.box(-.3,-.3,.3,.3,16,27,cp.TIN)
    def section(k):
        x,r,h = k*2,1.7-k*.21,26-.12*k*k
        return [(x,-r,h+r),(x,r,h+r),(x,r,h-r),(x,-r,h-r)]
    for k in range(5):
        p,q = section(k),section(k+1)
        for j in range(4):
            a.face((p[j-1],p[j],q[j],q[j-1]),cp.WHITE,RED if k%2==0 else IVORY)
    # C. A signal pair above the platform. The lamps face both approaches.
    for x in (695,713):
        a.place(x,493,0)
        a.box(-.35,-.35,.35,.35,15,19,cp.TIN)
        a.box(-.95,-.6,.95,.6,18,24,cp.WHITE,STEEL)
        for i,color in enumerate(((53,83,74),AMBER,(219,60,29))):
            h = 18.4+i*2
            a.box(-.57,-.68,.57,.68,h,h+1.1,cp.WHITE,color)
            a.box(-.84,-1,.84,1,h+1.1,h+1.32,cp.TIN)
