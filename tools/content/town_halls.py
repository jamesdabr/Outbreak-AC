"""Single-storey through buildings with shared player and infected clearances."""
from . import checkpoint as cp
from .town_architecture import AMBER, IVORY, RED, STEEL, TEAL
from .town_interiors import bed, counter, shelving

# Finish, floor and girder paint. The two six-unit center lanes stay clear.
HALLS = {
    'freight': (cp.STEELBLUE, cp.CONCRETE, AMBER),
    'coldstore': (cp.WHITE, cp.TILE, TEAL),
    'packing': (cp.SIDING, cp.PLANK, RED),
    'milking': (cp.BARN, cp.TILE, IVORY),
    'sawmill': (cp.PLANK, cp.DIRT, AMBER),
    'triage': (cp.WHITE, cp.TILE, RED),
    'gym': (cp.BRICK, cp.PLANK, TEAL),
    'arcade': (cp.BRICK, cp.TILE, RED),
    'hangar': (cp.TIN, cp.CONCRETE, TEAL),
    'boxcar': (cp.FREIGHT, cp.TIN, AMBER),
    'inspection': (cp.BLOCK, cp.CONCRETE, AMBER),
}


def fittings(a, use, x, y, side):
    """One 8 by 12 bay. Fixtures are tall, narrow, or low enough to step over."""
    if use in ('freight','coldstore'):
        skin = cp.CRATE if use=='freight' else cp.TIN
        a.solid(x,y,x+8,y+12,0,11,skin)
        for h in (0,4,8):
            a.box(x-.12,y-.12,x+8.12,y+12.12,h,h+.45,cp.WHITE,AMBER if use=='freight' else TEAL)
        if use=='coldstore':
            for i in range(3):
                a.box(x+1,y-.25,x+7,y-.13,8.6+i*.6,8.9+i*.6,cp.WHITE,STEEL)
    elif use=='packing':
        a.solid(x+2,y,x+6,y+12,0,2,cp.TIN)
        for j in range(y,y+12):
            a.box(x+2,j,x+6,j+.78,2,2.15,cp.WHITE,STEEL)
        for j in range(y+1,y+11,4):
            a.box(x+2.6,j,x+5.4,j+2.6,2.15,3,cp.CRATE)
            for i in range(3):
                a.box(x+2.9+i*.78,j+.4,x+3.55+i*.78,j+2,3,3.44,cp.WHITE,(RED,AMBER,TEAL)[i])
    elif use=='milking':
        if side:
            # Milk vats with a belt, outlet and overhead pipe.
            a.solid(x+1,y+2,x+7,y+10,0,10,cp.TIN)
            for h in (1,8):
                a.box(x+.85,y+1.86,x+7.15,y+10.14,h,h+.55,cp.WHITE,TEAL)
            a.box(x+3,y+5,x+5,y+7,10,13,cp.TIN)
            a.box(x+3,y,x+5,y+1,11,12,cp.TIN)
            a.box(x+3.5,y+1,x+4.5,y+2,2,3,cp.WHITE,RED)
        else:
            for j in (0,6,10):
                a.solid(x,y+j,x+8,y+j+2,0,3,cp.PLANK)
                a.box(x,y+j,x+8,y+j+.3,3,3.5,cp.TIN)
            a.box(x,y+2,x+8,y+10,.02,.05,cp.HAY)
    elif use=='sawmill':
        if side:
            a.solid(x,y+4,x+8,y+6,0,2.6,cp.PLANK)
            a.box(x+3,y+3,x+5,y+7,2.6,4.1,cp.TIN)
            a.box(x+3.6,y+1,x+4.4,y+9,4.1,5,cp.WHITE,AMBER)
        else:
            a.solid(x,y,x+6,y+12,0,1,cp.PLANK)
            for j in range(0,12,3):
                a.box(x-.1,y+j,x+6.1,y+j+2.65,1,1.45,cp.PLANK)
    elif use=='triage':
        bed(a,x,y+3,0,True)
        a.box(x,y+.1,x+8,y+.3,9,11,cp.MEDICAL)
    elif use=='arcade':
        counter(a,x,y+7,0,8,TEAL if side else RED)
        shelving(a,x,y,0,8,(AMBER,RED,IVORY))
        a.box(x-.2,y-.4,x+8.2,y+9,9,9.7,cp.AWNING)
    elif use=='gym':
        a.box(x,y,x+8,y+.3,.02,.05,cp.WHITE,IVORY)
        a.box(x,y,x+.3,y+12,.02,.05,cp.WHITE,IVORY)
        a.solid(x+3,y+1,x+5,y+11,0,1,cp.PLANK)
    elif use=='hangar':
        # A pair of wheeled litters and a bank of oxygen cabinets.
        if side:
            a.solid(x+1,y,x+3,y+12,0,11,cp.MEDICAL)
            for k in (0,4,8):
                a.box(x+.85,y+k,x+3.15,y+k+3.85,4,4.7,cp.WHITE,RED)
                a.box(x+.8,y+k+.7,x+1,y+k+1,5,7,cp.TIN,STEEL)
        else:
            bed(a,x,y+4,0,True)


def hall(a, use, width, depth):
    """Use two opposing portals and, on long sheds, lateral cross-aisles."""
    wall,tile,paint = HALLS[use]
    w,d = width,depth
    assert w%12==d%6==0 and (d<48 or d%12==0) and w>=24 and d>=12
    mid = w//2
    small = use in ('boxcar','inspection')
    h = 12 if small else 16
    cross = d>=48 and use not in ('coldstore','triage','gym')
    a.ground(0,0,w,d,tile,use)
    doors = [(mid,0,mid,6),(mid,d,mid,d-6)]
    for y in (0,d-2):
        for x,u in ((0,mid-6),(mid+6,w)):
            a.solid(x,y,u,y+2,0,h,wall)
        a.solid(mid-6,y,mid+6,y+2,h-2,h,cp.WHITE,paint)
        a.box(mid-6,y,mid+6,y+2,.02,.05,cp.STRIPE if use in ('freight','boxcar') else cp.TRIM)
    for side,x in enumerate((0,w-2)):
        if cross:
            a.solid(x,2,x+2,d//2-6,0,h,wall)
            a.solid(x,d//2+6,x+2,d-2,0,h,wall)
            a.solid(x,d//2-6,x+2,d//2+6,h-2,h,cp.WHITE,paint)
            doors.append((w*side,d//2,6 if not side else w-6,d//2))
        else:
            a.solid(x,2,x+2,d-2,0,h,wall)
        if not small:
            for y in (3,d-15) if d>=30 else (3,):
                fittings(a,use,w-11 if side else 3,y,side)
        for y in (0,d-2):
            a.box(x-.18,y-.18,x+2.18,y+2.18,0,h,cp.WHITE,paint)
    a.solid(0,0,w,d,h-1,h,cp.TIN)
    a.outline([(0,0),(w,0),(w,d),(0,d)],doors)
    if use in ('sawmill','packing','milking'):
        for x in (-1,w+1):
            a.face(((x,-1,h),(x,d+1,h),(mid,d+1,h+6),(mid,-1,h+6)),cp.SHINGLE,IVORY)
            for y in (-1,d+1):
                a.face(((x,y,h),(mid,y,h),(mid,y,h+6),(x,y,h)),wall,IVORY)
    elif use=='boxcar':
        for x in (0,w-1):
            for y in range(0,d,3):
                a.box(x-.3,y,x+1.3,y+.5,0,h,cp.TIN,STEEL)
        for x in (1,w-5):
            for y in (-.5,d-.1):
                a.box(x,y,x+4,y+.6,0,2,cp.WHITE,STEEL)
    elif use=='inspection':
        for x in (1,w-5):
            for y in (-.2,d):
                a.box(x,y,x+4,y+.2,3,8,cp.WHITE,STEEL)
                a.box(x+.2,y-.06,x+3.8,y+.26,3.3,7.7,cp.WHITE,(56,93,104))
    elif use=='gym':
        for x in (2,w-2):
            a.box(x-.22,d/2-4,x+.22,d/2+4,8,13,cp.WHITE,IVORY)
            i = x if x==2 else x-2
            a.box(i,d/2-1,i+2,d/2+1,8.6,9,cp.WHITE,RED)
    elif use=='arcade':
        a.box(0,-4,w,0,11,12,cp.AWNING)
    for y in range(5,d-2,12):
        a.box(1,y,w-1,y+1,h-2,h-1,cp.WHITE,STEEL)
        a.box(mid-4,y,mid+4,y+1,h-2.2,h-2,cp.WHITE,(203,184,140))
    if use in ('packing','milking','triage','freight'):
        a.sign(mid,-.25,h-4,dict(packing='FRUIT',milking='DAIRY',triage='CLINIC',freight='DEPOT')[use])
    for y in range(-3,d+6,6):
        a.anchors.append(a.point(mid-3,y))
    if cross:
        for x in range(-3,w+6,6):
            a.anchors.append(a.point(x,d//2-3))
    a.aisles.append(dict(name=use,origin=a.origin,turns=a.turns,width=w,depth=d,cross=cross))
