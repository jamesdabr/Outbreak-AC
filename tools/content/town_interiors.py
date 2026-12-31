"""Low-poly furniture built in local coordinates, with gameplay-sized collision."""
from . import checkpoint as cp
from .town_architecture import AMBER, GLASS, IVORY, RED, STEEL, TEAL

LINEN = (155, 151, 132)
OAK = (133, 107, 82)
DENIM = (54, 78, 91)
MINT = (72, 132, 118)


def bed(a, x, y, z, medical):
    # Seats and beds are low enough for the infected to step onto.
    metal = STEEL if medical else OAK
    a.solid(x,y,x+8,y+4,z,z+1,cp.WHITE,metal)
    z-=.6
    a.box(x-.05,y,x+8.05,y+4,z+1.6,z+2,cp.WHITE,LINEN)
    a.box(x+5.8,y+.35,x+7.7,y+3.65,z+2,z+2.44,cp.WHITE,IVORY)
    a.box(x-.12,y-.1,x+5.4,y+4.1,z+1.43,z+2.13,cp.WHITE,MINT if medical else DENIM)
    a.box(x+.8,y-.13,x+1.3,y+4.13,z+2.12,z+2.19,cp.WHITE,LINEN)
    a.box(x+7.7,y,x+8,y+4,z+1.6,z+3.1,cp.WHITE,metal)
    if medical:
        for b in (y,y+4):
            a.box(x+2,b-.12,x+6,b+.12,z+2.36,z+2.56,cp.WHITE,IVORY)
            for k in (2,6):
                a.box(x+k-.1,b-.1,x+k+.1,b+.1,z+1.5,z+2.54,cp.WHITE,STEEL)
        a.box(x+7.55,y+.2,x+7.75,y+.4,z+2,z+7,cp.WHITE,STEEL)
        a.box(x+6.3,y+.15,x+7.8,y+.45,z+6.8,z+7,cp.WHITE,STEEL)
        a.box(x+6.3,y+.02,x+7.1,y+.6,z+5.1,z+6.8,cp.WHITE,MINT)


def counter(a, x, y, z, length, top, computer=False):
    a.solid(x,y,x+length,y+2,z,z+2.6,cp.PLANK,OAK)
    a.box(x-.18,y-.12,x+length+.18,y+2.12,z+2.6,z+2.85,cp.WHITE,top)
    for k in range(0,length-1,2):
        a.box(x+k+.12,y+2,x+k+1.88,y+2.06,z+.3,z+2.4,cp.WHITE,top)
        a.box(x+k+.7,y+2.06,x+k+1.3,y+2.14,z+1.85,z+2,cp.WHITE,STEEL)
    if computer:
        a.box(x+1.9,y+.6,x+2.2,y+.9,z+2.85,z+3.6,cp.WHITE,STEEL)
        a.box(x+.6,y+.7,x+3.5,y+1,z+3.4,z+5.3,cp.WHITE,STEEL)
        a.box(x+.85,y+1,x+3.25,y+1.03,z+3.65,z+5.05,cp.WHITE,GLASS)
        a.box(x+1,y+1.15,x+3.3,y+1.85,z+2.86,z+2.94,cp.WHITE,STEEL)


def couch(a,x,y,z,cloth):
    a.solid(x,y,x+8,y+4,z,z+1,cp.WHITE,cloth)
    z-=.6
    a.box(x,y,x+8,y+1,z+1.6,z+3.6,cp.WHITE,cloth)
    for i in (0,7):
        a.box(x+i,y,x+i+1,y+4,z+1.6,z+2.5,cp.WHITE,cloth)
    for i in (1,4):
        a.box(x+i+.05,y+1,x+i+2.95,y+3.85,z+1.6,z+1.82,cp.WHITE,cloth)


def shelving(a,x,y,z,length,stock):
    # Full-height racking keeps the top shelf from becoming a safe ledge.
    a.solid(x,y,x+length,y+2,z,z+10,cp.WHITE,STEEL)
    for row in range(5):
        h=z+.4+row*1.8
        a.box(x-.1,y-.18,x+length+.1,y+2.2,h,h+.22,cp.WHITE,IVORY)
        for j in range(length//2):
            hue=stock[(row+j*2)%len(stock)]
            a.box(x+j*2+.15,y-.14,x+j*2+1.85,y+2.12,h+.22,
                  h+1.25+.3*((j+row)%2),cp.WHITE,hue)


def furnish(a, use, width, y, z, accent):
    """Reserve the front six units by every room door for approach and turns."""
    x=width-12
    if use in ('bedroom','treatment','ward'):
        bed(a,x+2,y+2,z,use!='bedroom')
        if use=='ward' and width>=54:
            bed(a,x-10,y,z,True)
        elif use=='bedroom':
            a.box(x+1,y+7,x+9,y+12,z+.02,z+.06,cp.WHITE,accent)
            a.box(x+1.25,y+7.25,x+8.75,y+11.75,z+.06,z+.08,cp.WHITE,OAK)
        elif use=='treatment':
            a.box(x+3,y+.08,x+8,y+.3,z+4,z+7,cp.MEDICAL)
    elif use in ('lounge','waiting','breakroom'):
        couch(a,x+1,y+2,z,accent)
        if width>=54:
            couch(a,x-9,y,z,accent)
        a.box(x+1,y+7,x+9,y+12,z+.02,z+.06,cp.WHITE,TEAL if use=='waiting' else OAK)
        a.solid(x+3,y+8,x+7,y+10,z,z+1.4,cp.PLANK)
    elif use=='kitchen':
        counter(a,x-2,y,z,12,IVORY)
        a.box(x+5,y+.2,x+8,y+1.8,z+2.86,z+2.91,cp.WHITE,STEEL)
        for j in range(3):
            a.box(x+j*4-2,y,x+j*4+1.9,y+1.8,z+5,z+8,cp.PLANK,OAK)
        a.solid(x+6,y+7,x+10,y+9,z,z+2.4,cp.PLANK)
    elif use in ('desk','registration','nurses','checkout'):
        counter(a,x,y+4,z,10,accent,True)
        if use=='desk' and width>=48:
            counter(a,x-6,y,z,8,IVORY,True)
        if use in ('registration','nurses'):
            a.box(x+5,y+6.1,x+9,y+6.22,z+.25,z+2.55,cp.MEDICAL)
    elif use in ('groceries','stock','records','library','parts'):
        colors={'groceries':(RED,AMBER,MINT,IVORY),'parts':(STEEL,RED,AMBER),
                'library':(MINT,RED,OAK,DENIM)}.get(use,(OAK,STEEL,LINEN))
        for row in (0,10):
            shelving(a,max(32,width-18),y+row,z,min(16,width-34),colors)
    elif use=='radio':
        counter(a,x,y+6,z,10,STEEL,True)
        for i in range(3):
            b=x+3+i*2
            a.box(b,y+6,b+1.8,y+7.5,z+2.8,z+4.4,cp.WHITE,STEEL)
            a.box(b+.2,y+7.5,b+1.1,y+7.6,z+3.3,z+4,cp.WHITE,MINT)
            a.box(b+.2,y+6.2,b+.34,y+6.34,z+4.4,z+7,cp.WHITE,STEEL)
    elif use=='classroom':
        # Chalkboard, ruled lesson lines and two banks of student desks.
        a.box(width-2.7,y+1,width-2.3,y+13,z+3,z+8,cp.PLANK)
        a.box(width-2.8,y+1.3,width-2.7,y+12.7,z+3.3,z+7.7,cp.WHITE,(32,62,52))
        for j,length in enumerate((7,4,6)):
            a.box(width-2.9,y+3,width-2.8,y+3+length,z+6-j,z+6.13-j,cp.WHITE,IVORY)
        for i in range(width-10,35,-6):
            for j in (y+1,y+8):
                a.solid(i,j,i+2,j+4,z,z+2,cp.PLANK)
                a.box(i-.2,j-.2,i+2.2,j+4.2,z+2,z+2.3,cp.WHITE,OAK)
                a.box(i+.3,j+.5,i+1.6,j+2.5,z+2.3,z+2.35,cp.WHITE,LINEN)
                a.solid(i-2,j+1,i,j+3,z,z+1,cp.WHITE,DENIM)
    elif use=='lockers':
        a.solid(x-2,y,x+10,y+2,z,z+8,cp.WHITE,STEEL)
        for i in range(x-2,x+10,2):
            a.box(i+.1,y+2,i+1.9,y+2.1,z+.25,z+7.8,cp.WHITE,DENIM)
            for h in (6,6.5,7):
                a.box(i+.4,y+2.1,i+1.6,y+2.2,z+h,z+h+.2,cp.WHITE,STEEL)
            a.box(i+.2,y+2.1,i+.45,y+2.3,z+3,z+4,cp.WHITE,IVORY)
    elif use=='booths':
        for i in range(width-11,33,-10):
            for j in (y+1,y+9):
                couch(a,i,j,z,RED)
            a.solid(i+1,y+6,i+7,y+8,z,z+2,cp.WHITE,STEEL)
            a.box(i+.8,y+5.8,i+7.2,y+8.2,z+2,z+2.4,cp.WHITE,LINEN)
    elif use in ('stalls','hay'):
        if use=='hay':
            a.solid(x,y,x+10,y+12,z,z+20,cp.HAY)
            for h in (4,8,12,16):
                a.box(x-.2,y-.1,x+10,y+12.1,z+h,z+h+.24,cp.PLANK)
        else:
            for j in (y,y+6,y+12):
                a.solid(x,j,x+10,j+2,z,z+3,cp.PLANK)
                a.box(x-.1,j,x+1,j+2,z,z+6,cp.PLANK)
            a.box(x,y+2,x+10,y+12,z+.02,z+.05,cp.HAY)
    elif use=='cargo':
        # Full-height pallet racks leave no standable crate tops between
        # the mezzanine and the warehouse roof.
        a.solid(x+2,y,x+10,y+12,z,z+20,cp.CRATE)
        for h in (0,6,12,18):
            a.box(x+1.7,y-.2,x+10,y+12.2,z+h,z+h+.65,cp.WHITE,AMBER)
        for j in (0,6,12):
            a.box(x+1.5,y+j-.2,x+2.2,y+j+.2,z,z+20,cp.WHITE,STEEL)
        a.box(x,y,x+1.5,y+12,z+.02,z+.05,cp.STRIPE)
    else:
        raise ValueError(f'Unknown room {use}')
