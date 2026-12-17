"""Blackwood Screamer. A shared intake opens into a call or an acid spit."""
from math import cos, pi, sin

if __package__:
    from .farmhand import leg_pose, rotate
else:
    from farmhand import leg_pose, rotate


CLIPS = [('breathe', 'idle', 9, 0), ('lope', 'run', 24, 4),
         ('inhale', 'crouch idle', 24, 0), ('scream', 'attack', 20, 0),
         ('spit', 'jump', 30, 0), ('recoil', 'pain', 30, 0),
         ('collapse', 'death', 24, 0)]

# UV ring center in the source pose, then the two front and two rear
# positions on the new jacket, wrists and fingers, ordered left to right.
_ARM = {
    389: (172, 144, 490, 765, 1110),
    419: (189, 130, 499, 756, 1128),
    441: (194, 131, 497, 754, 1126),
    460: (205, 120, 509, 742, 1135),
    494: (221,  98, 533, 718, 1156),
    543: (244,  70, 562, 689, 1184),
    574: (257,  56, 577, 675, 1199),
    582: (258,  55, 578, 674, 1200),
    603: (257,  54, 576, 675, 1198),
    631: (267,  43, 590, 663, 1211),
    663: (270,  40, 592, 662, 1213),
    686: (259,  46, 581, 670, 1206),
    690: (251,  51, 581, 672, 1204),
    604: (249,  73, 558, 694, 1181),
    632: (239,  83, 550, 703, 1172),
    657: (231,  86, 545, 706, 1169),
}


def uv(name, part, side, rear, u, v):
    if part == 'arm' and v in _ARM:
        source, *centers = _ARM[v]
        direction = -side if rear else side
        delta = u - (937 if rear else 318) - direction*source
        scale = .48 if v in (632, 657) else .86
        u = centers[2*rear + (direction > 0)] + delta*scale
    elif part == 'head':
        u += 10 if rear else -11
        if not rear:
            v = v - 11*max(0, 1-abs(v-75)/65)
    elif part == 'torso':
        v = min(646, v)
        if v < 200:
            u += 8 if rear else -7
    elif part == 'boot':
        u += 3 if rear else -4
    return u/1254, v/1254


def smooth(t):
    t = min(1, max(0, t))
    return t*t*(3-2*t)


def pose(vertices, phase, stride, clip):
    a = phase*2*pi
    t = phase*24/23
    # Both releases start from the final intake pose. A scream holds the
    # chest open and quivers. A spit snaps forward as the sac empties.
    inhale = smooth(t) if clip == 'inhale' else 0
    call = spit = 0
    if clip in ('scream', 'spit'):
        inhale = 1-smooth(t/.30)
        if clip == 'scream':
            call = (1-inhale)*smooth((1-t)/.32)
        else:
            spit = (1-inhale)*smooth((1-t)/.70)
    recoil = sin(pi*t**.55) if clip == 'recoil' else 0
    fall = smooth(t/.89) if clip == 'collapse' else 0
    settle = sin(pi*smooth((t-.78)/.22)) if clip == 'collapse' else 0
    breath = sin(a) if clip == 'breathe' else 0
    shake = .05*call*sin(6*a)
    hip = 3.02 - .24*inhale - .31*spit - .21*recoil + .035*breath
    if stride:
        hip -= .08*cos(2*a)
    sway = (.095*sin(a) if stride else 0) + .18*recoil + .035*call*sin(3*a+.4)
    if clip == 'breathe':
        sway = .041*cos(a-.3)
    pitch = -.08 + .26*inhale + .19*call - .49*spit + .31*recoil + .15*fall - .04*settle
    throat = .22 + .06*breath + .32*inhale + .24*call + shake - .18*spit
    legs = {side: leg_pose(side, phase, stride, hip, False) for side in (-1, 1)}

    for f, x, z, part, side in vertices:
        if part in ('leg', 'boot'):
            ankle, lift, knee, knee_z = legs[side]
            upper = min(1, max(0, (z-1.84)/1.18))
            lower = 1 if part == 'boot' else min(1, max(0, (1.84-z)/1.31))
            mid = 1-upper-lower
            f += lower*(ankle+.126-side*.334) + mid*(knee-.154-side*.145)
            z += lower*lift + mid*(knee_z-1.84) + upper*(hip-3.02)
            x += sway*(1-lower)
        else:
            if part == 'torso':
                # Project just the forward rings of the throat. Keep the
                # shoulder sockets in place as the vocal sac swells.
                sac = smooth((z-4.0)/.60)*smooth((5.18-z)/.38)
                f += throat*sac*smooth((f-.18)/.34)
                z += .47*smooth((z-4.78)/.39)
            elif part == 'head':
                jaw = smooth((5.40-z)/.25)*smooth((f-.51)/.20)
                z -= jaw*(.06*inhale + .17*call + .09*spit + shake)
                f, z = rotate(f, z, .4, 5.1, .17+.29*call+.38*spit+shake)
                z += .47
                x += (z-5.5)*(.09*call*cos(5*a) + .04*recoil*cos(a))
            elif part == 'arm':
                swing = -.32*side*cos(a-.25) if stride else .05*side*breath
                elbow = smooth((4.14-z)/.36)*(.17+.61*inhale+.26*recoil)
                f, z = rotate(f, z, .14, 4.01, elbow)
                f, z = rotate(f, z, .17, 4.72, swing+.28*inhale-.56*spit-.3*call-.33*fall)
                spread = .07+.82*call+.24*spit+.38*recoil+.28*fall
                x, z = rotate(x, z, .54*side, 4.72, spread*side)
            f, z = rotate(f, z, 0, 3.02, pitch)
            x += sway
            z += hip-3.02
        if fall:
            # Tip onto the back, then settle with the mouth facing up.
            f, z = rotate(f, z, 0, 0, fall*pi/2)
            z += .42*fall + .055*settle
        yield 16*f, 16*x, 16*max(0, z)
