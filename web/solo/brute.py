"""Brute skin and seven clips on the upright Blackwood mesh."""
from math import atan2, cos, pi, sin, sqrt

# The two locomotion cycles travel 4 and 16 world units per second.
CLIPS = [('heave', 'idle', 9, 0), ('trudge', 'run', 20, 4.8),
         ('brace', 'crouch idle', 20, 0), ('charge', 'attack', 48, 8),
         ('stun', 'pain', 10, 0), ('fall', 'death', 23, 0),
         ('slam', 'jump', 20, 0)]

# Source arm center and radius, then the matching center and radius in the
# foundry worker's atlas, all measured from the body axis. The three thumb
# rings sample the folded knuckles on the inside of each closed fist.
_ARM = {
    234: (103, 10, 136, 35), 257: (118, 23, 156, 48),
    295: (136, 30, 162, 53), 351: (152, 33, 183, 57),
    389: (172, 32, 198, 54), 419: (189, 37, 216, 52),
    441: (194, 31, 223, 56), 460: (205, 20, 224, 53),
    494: (221, 22, 234, 49), 543: (244, 15, 251, 29),
    574: (257, 12, 260, 23), 582: (258, 14, 260, 24),
    603: (257, 19, 251, 43), 631: (267, 15, 246, 52),
    663: (270, 11, 247, 49), 686: (259, 8, 244, 27),
    690: (251, 4, 241, 17), 604: (249, 6, 231, 12),
    632: (239, 6, 212, 12), 657: (231, 4, 213, 10),
}


# Fold the open fingers into a fist. Each ring lists the upright center
# and its depth/width radii followed by the fitted radius at the knuckles.
_HAND = {
    574: (125, 64, 171, 16, 18, .24), 582: (133, 66, 171, 17, 20, .24),
    603: (146, 72, 174, 23, 25, .34), 631: (157, 73, 175, 23, 21, .38),
    663: (162, 74, 173, 14, 17, .35), 686: (177, 74, 164, 10, 14, .24),
    699: (188, 74, 155, 5, 10, .12), 604: (156, 70, 163, 10, 12, .14),
    632: (173, 71, 150, 9, 12, .14), 657: (173, 71, 146, 6, 10, .09),
}
_SCALE = 5.95/1230


def uv(name, part, side, rear, u, v):
    axis = 937 if rear else 318
    sign = -side if rear else side
    if part == 'arm':
        old, width, center, radius = _ARM[v]
        u = axis + sign*center + (u-axis-sign*old)*radius/width
        if not rear:
            u -= 5
    elif part == 'torso':
        u = axis + (u-axis)*(1.29 if v < 458 else 1.19)
        if not rear:
            u -= 4
    elif part == 'head':
        # Align the recessed eyes, broken nose and gritted teeth.
        if not rear:
            u += 2
            v = max(24, v-14)
    elif part in ('leg', 'boot'):
        u += sign*(min(13, max(0, (v-675)*.04)) if part == 'leg' else 9)
        if not rear:
            u -= 4
    return u/1254, v/1254


def sat(x):
    return max(0, min(1, x))


def rotate(f, z, pivot, height, angle):
    c, s = cos(angle), sin(angle)
    return pivot+(f-pivot)*c-(z-height)*s, height+(f-pivot)*s+(z-height)*c


def leg(side, phase, stride, hip, charge):
    # Plant each boot for half of the cycle. Solve the knee so the two bone
    # lengths stay equal through the deep bend before the charge.
    p = (phase + (.5 if side < 0 else 0)) % 1
    swing = max(0, p*2-1)
    ankle = stride*(.25-p+swing*swing*(3-2*swing)) if stride else side*.32
    lift = (.72 if charge else .37)*sin(pi*swing)**2 if stride else 0
    h = hip - .53 - lift
    bend = sqrt(max(0, 1.42**2/(h*h+ankle*ankle)-.25))
    knee, knee_z = .5*ankle+h*bend, hip-.5*h+ankle*bend
    return (ankle, lift, knee, knee_z, atan2(knee, hip-knee_z),
            atan2(ankle-knee, knee_z-.53-lift))


def pose(vertices, phase, stride, clip):
    t = min(1, phase*24/23)
    a = phase*2*pi
    charging = clip == 'charge'
    # Sink into a crouch, swing one shoulder forward and keep it there as
    # the sprint starts. Impact throws the head back before it slumps.
    brace = sat(t*1.3) if clip == 'brace' else 0
    drive = 1 if charging else brace**2*(3-2*brace)
    shock = sin(pi*sat(t*5)) if clip == 'stun' else 0
    daze = sin(pi*t)**.6 if clip == 'stun' else 0
    fall = sat((t-.08)*1.35) if clip == 'fall' else 0
    breath = .055*sin(a) if clip == 'heave' else 0
    # Both hands rise, then drive down at frame 14 (700 ms). Keep the
    # feet planted while the knees and hips absorb the impact.
    lift_arms = drop = 0
    if clip == 'slam':
        frame = phase*24
        lift_arms = sin(.5*pi*sat(frame/9))**2 * cos(.5*pi*sat((frame-9)/5))**2
        drop = sin(.5*pi*sat((frame-9)/5))**2 * cos(.5*pi*sat((frame-14)/9))**2
    hip = 3.02 - .61*drive - .44*daze + breath*.35 - 1.35*drop
    if stride:
        hip -= (.16 if charging else .10)*cos(2*a)
    lean = .12 + .59*drive + .48*daze - .53*shock + breath + 1.18*drop - .24*lift_arms
    twist = .39*drive + (.10 if stride else .03)*cos(a)
    sway = (.12 if stride else .035)*sin(a) + .16*daze*sin(2*a)
    legs = {side: leg(side, phase, stride, hip, charging) for side in (-1, 1)}
    falling = []
    for f, x, z, part, side in vertices:
        if part in ('leg', 'boot'):
            ankle, lift, knee, knee_z, thigh, shin = legs[side]
            upper = sat((z-1.84)/1.18)
            lower = 1 if part == 'boot' else sat((1.84-z)/1.31)
            mid = 1-upper-lower
            f = 1.24*(f-lower*(-.126+.334*side)-mid*(.154+.145*side))
            if part == 'leg':
                # Keep the calf round when the supporting knee bends.
                blade = sat((1.99-z)/.32)
                angle = (thigh*(1-blade)+shin*blade)*sat((z-.53)*3)*sat((3.02-z)*3)
                z += f*sin(angle)
                f *= cos(angle)
            f += ankle*lower+knee*mid
            z += lift*lower+(knee_z-1.84)*mid+(hip-3.02)*upper
            x = 1.42*x + side*.11*mid + sway*(1-lower)
        else:
            weight = 1 if part == 'arm' else sat((z-3.02)/1.66)
            if part == 'arm':
                row = round(1236-z/_SCALE)
                if row in _HAND:
                    origin, shift, offset, depth, width, radius = _HAND[row]
                    thumb = row in (604, 632, 657)
                    x = (x/_SCALE-side*offset)*radius/width + side*(1.14 if thumb else 1.39)
                    f = (f/_SCALE-origin-side*shift)*radius/depth + (.71 if thumb else .55)
                    z += (z-3.19)*.21
                else:
                    wrist = sat((3.95-z)/.78)
                    center = .53+.19*sat((4.74-z)/.78)+.11*wrist
                    x = (x-side*center)*(2.2+.29*wrist) + side*(center*1.65+.07)
                    forward = .16+(.46+.32*side)*wrist
                    f = (f-forward)*(1.55+1.35*wrist)+.19+.34*wrist
                elbow = sat((4.08-z)/.24)*(.10+.64*drive+.12*shock)
                swing = -side*cos(a-.21)*(.21 if charging else .38 if stride else .05)
                f, z = rotate(f, z, .17, 4, elbow)
                f, z = rotate(f, z, .18, 4.72, swing+.35*drive-.30*shock+2.65*lift_arms+.38*drop)
            elif part == 'head':
                x = (x+.22*(z-5.08))*1.31
                z -= .16*x
                f = .43+1.19*(f-.43)
                f, z = rotate(f, z, .43, 5.07, .55*drive-.32*daze+.32*shock)
            else:
                x *= 1.42+.36*weight
                f *= 1.45+.18*weight
            f += twist*x*weight
            f, z = rotate(f, z, 0, 3.02, -lean)
            x += sway
            z += hip-3.02 + breath*weight
        if fall:
            # Pitch backward from the boots, then settle across the back.
            f, z = rotate(f, z, 0, .76, 1.62*fall**1.6)
            falling.append((f, x, z))
        else:
            yield 16*f, 16*x, 16*z*1.22

    if falling:
        # The support point moves from the heel to the back during the fall.
        floor = min(z for _, _, z in falling)
        for f, x, z in falling:
            yield 16*f, 16*x, 16*(z-floor)*1.22
