"""Blackwood landmarks at the ends of the highway and inside the four task sites."""
from . import checkpoint as cp
from .town_architecture import AMBER, GLASS, IVORY, RED, STEEL, TEAL
from .town_interiors import OAK, counter, shelving


def ridge(d):
    """A radio hut on the ridge. Offset doors shield the console from the court."""
    a = d.a
    d.lane([(368,57),(368,81),(388,81)],cp.CONCRETE,10)
    d.lane([(362,126),(362,166)],cp.ROAD,10)
    d.parcel(353,87,0,(-5,-6,38,42))
    a.ground(0,0,30,36,cp.TILE,'relay')
    a.outline([(0,0),(30,0),(30,36),(0,36)],
              [(18,0,18,6),(12,36,12,30),(30,12,24,12)])
    for y,x in ((0,12),(34,6)):
        a.solid(0,y,x,y+2,0,13,cp.BLOCK)
        a.solid(x+12,y,30,y+2,0,13,cp.BLOCK)
        a.solid(x,y,x+12,y+2,10,13,cp.WHITE,TEAL)
    a.solid(0,2,2,34,0,13,cp.BLOCK)
    a.solid(28,2,30,6,0,13,cp.BLOCK)
    a.solid(28,18,30,34,0,13,cp.BLOCK)
    a.solid(28,6,30,18,10,13,cp.WHITE,TEAL)
    # A bank of equipment breaks the line through both outside doors.
    a.solid(16,20,28,22,0,12,cp.TIN,STEEL)
    for x in (17,21,25):
        for h in (2,4,6,8):
            a.box(x,19.75,x+2.5,20,h,h+1.5,cp.WHITE,GLASS)
            a.box(x+.2,19.65,x+.6,19.75,h+.3,h+.7,cp.WHITE,AMBER)
    counter(a,19,30,0,8,TEAL,True)
    shelving(a,3,3,0,8,(OAK,IVORY,TEAL))
    a.solid(0,0,30,36,12,13,cp.TIN)
    for y in (-.2,35.8):
        a.box(-.35,y,30.35,y+.4,12,13.4,cp.WHITE,TEAL)
    # A striped aerial, with crossed elements and a beacon visible from campus.
    for i in range(6):
        a.box(5,24,6,25,13+2*i,15+2*i,cp.WHITE,RED if i%2 else IVORY)
    for h,length in ((19,5),(22,3)):
        a.box(5.3,24-length,5.7,25+length,h,h+.35,cp.TIN)
        a.box(5-length,24.3,6+length,24.7,h,h+.35,cp.TIN)
    a.box(4.8,23.8,6.2,25.2,25,26,cp.WHITE,(223,68,35))
    d.site.light(366,102,10,18,(87,116,124))
    for x,y in ([(15,j) for j in (-3,3,9)]+[(i,9) for i in (9,21,27,33)]
                +[(9,j) for j in range(15,40,6)]):
        a.anchors.append(a.point(x,y))
    d.drops[650,232] = a.point(21,27)


def woods(d):
    """Open trail shelter. The timber store masks the turn onto the rear path."""
    a = d.a
    d.lane([(540,936),(578,936),(578,954),(646,954),(646,936)],width=10)
    d.parcel(587,945,0,(-6,-6,54,24),cp.DIRT)
    a.ground(0,0,48,18,cp.PLANK,'trailhead')
    a.outline([(0,0),(48,0),(48,18),(0,18)],
              [(12,0,12,6),(36,0,36,6),(0,9,6,9),(48,9,42,9)])
    a.solid(0,16,48,18,0,12,cp.PLANK)
    for x in (0,22,46):
        a.solid(x,0,x+2,2,0,12,cp.PLANK)
        a.box(x-.1,-.1,x+2.1,2.1,2.5,4,cp.WHITE,RED)
    a.solid(0,0,48,18,11,12,cp.SHINGLE)
    for x in range(0,48,6):
        a.box(x,-1,x+.5,19,10.5,11,cp.PLANK)
    a.solid(20,0,28,6,0,11,cp.PLANK)
    for h in range(0,10,2):
        for x in range(20,28,2):
            a.box(x+.12,-.24,x+1.88,.1,h+.12,h+1.88,cp.WHITE,OAK)
    # Trail map, two low benches and a hanging rescue locker.
    a.box(4,15.7,18,16,4,10,cp.WHITE,TEAL)
    for x,h in ((6,6),(9,7),(12,6),(15,8)):
        a.box(x,15.5,x+3,15.7,h,h+.45,cp.WHITE,IVORY)
    for x in (4,32):
        a.solid(x,13,x+12,15,0,1,cp.PLANK)
    a.box(34,15.5,42,16,4,9,cp.MEDICAL)
    d.site.light(623,955,9,16,(140,103,60))
    for x in range(-3,52,6):
        a.anchors.append(a.point(x,9))
    for x in (9,39):
        a.anchors.extend(a.point(x,y) for y in (-3,3,9))
    d.drops[464,770] = a.point(39,9)


def terminals(d):
    # The task and supply positions stay in the center aisle. Place the
    # equipment to one side so two bodies can pass during an interaction.
    a = d.a
    for (x,y,_),paint in zip(cp.TERMINALS,(TEAL,RED,OAK,AMBER)):
        a.place(x,y,0)
        a.solid(5,-2,7,2,0,10,cp.TIN,STEEL)
        a.box(4.84,-2,5,2,7,8,cp.WHITE,paint)
        a.box(4.72,-1.7,4.86,1.7,4,6.7,cp.WHITE,GLASS)
        for i in range(3):
            a.box(4.66,-1.4,4.73,1.1-i*.5,4.6+i*.6,4.78+i*.6,cp.WHITE,(143,198,132))
        a.box(4.75,-1.5,5,1.5,3,3.5,cp.WHITE,IVORY)
        for j in (-1.4,.8):
            a.box(4.87,j,5,j+.6,8.6,9.3,cp.WHITE,(232,164,63))
        d.site.light(x+3,y,7,9,(58,70,54))
