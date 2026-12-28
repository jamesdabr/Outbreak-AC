"""Apex atlas and six full-body clips for the shared MD3 exporter."""
from math import cos, pi, sin, sqrt

# The roar finishes with both hands overhead. The slam contacts at frame 18.
CLIPS = [('watch', 'idle', 8, 0), ('advance', 'run', 20, 6),
         ('roar', 'crouch idle', 16, 0), ('slam', 'attack', 30, 0),
         ('recover', 'pain', 12, 0), ('fall', 'death', 16, 0)]

# Ring centers in pixels from the body axis. The right arm has a much larger
# plate and gauntlet than the opposite arm. The last three rings are the thumb.
_ARM = {
    # y   source  armored  bare  width
    234: (103, 128, 104, 1.1), 257: (118, 145, 117, 1.2),
    295: (136, 150, 135, 1.03), 351: (152, 158, 146, .90),
    389: (172, 184, 166, 1.1), 419: (189, 202, 186, 1.1),
    441: (194, 210, 194, 1.2), 460: (205, 215, 202, 1.35),
    494: (221, 231, 221, 1.2), 543: (244, 256, 247, 1.1),
    574: (257, 264, 258, 1.15), 582: (258, 264, 259, 1.15),
    603: (257, 266, 259, 1), 631: (267, 277, 272, 1),
    663: (270, 276, 272, 1), 686: (259, 260, 262, 1),
    690: (251, 255, 255, 1), 604: (249, 234, 235, 1),
    632: (239, 221, 224, 1), 657: (231, 220, 221, 1)
}


def uv(name, part, side, rear, u, v):
    axis = 937 if rear else 318
    direction = -side if rear else side
    if part == 'arm':
        source, armored, bare, width = _ARM[v]
        target = armored if side < 0 else bare
        u = axis + direction*target + width*(u-axis-direction*source)
    elif part == 'torso':
        u = axis + (u-axis)*(.94 if v == 401 else 1)
    elif part in ('leg', 'boot'):
        # The boot cuffs taper inward and sit slightly wider than the template.
        if v >= 1104:
            u = axis + direction*26 + (u-axis)*.84
        else:
            u += direction*min(11, max(0, (v-920)*.10))
    elif part == 'head':
        u += 3 if rear else 2
    return u/1254, v/1254


def ramp(t, start, end):
    u = min(1, max(0, (t-start)/(end-start)))
    return u*u*(3-2*u)


def rotate(f, z, angle):
    return f*cos(angle)-z*sin(angle), f*sin(angle)+z*cos(angle)


def pose(vertices, phase, stride, clip):
    a = phase*2*pi
    t = phase*24/23
    walking = clip == 'advance'
    breath = sin(a) if clip == 'watch' else 0
    windup = ramp(t, .1, 1) if clip == 'roar' else 0
    if clip == 'slam':
        windup = 1-ramp(t, .16, 18/23)
    impact = ramp(t, .34, 18/23) if clip == 'slam' else 0
    if clip == 'recover':
        impact = 1-ramp(t, .13, 1)
    kneel = ramp(t, 0, .52) if clip == 'fall' else 0
    topple = ramp(t, .34, .94) if clip == 'fall' else 0
    hip = 2.98 - 1.2*impact - .96*kneel + .045*breath
    hip += -.105*cos(2*a) if walking else 0
    sway = .13*sin(a) if walking else .025*breath
    lean = .13 - .28*windup + 1.03*impact + .12*kneel
    scale = 1.48
    legs = {}
    for side in (-1, 1):
        # Lock each planted boot in world space for half the stride. Solve
        # the knee halfway between the hip and boot plus a perpendicular.
        p = (phase + (.5 if side < 0 else 0)) % 1
        swing = max(0, 2*p-1)
        foot = stride/scale*(.25-p+ramp(swing, 0, 1)) if walking else .22*side
        lift = .33*sin(pi*swing)**2 if walking else 0
        h = hip-.53-lift
        bend = sqrt(max(0, 1.37**2/(h*h+foot*foot)-.25))
        legs[side] = foot, lift, .5*foot+h*bend, hip-.5*h+foot*bend

    fallen = []
    for f, x, z, part, side in vertices:
        if part in ('leg', 'boot'):
            foot, lift, knee, knee_z = legs[side]
            upper = min(1, max(0, (z-1.84)/1.18))
            lower = 1 if part == 'boot' else min(1, max(0, (1.84-z)/1.31))
            mid = 1-upper-lower
            f += lower*(foot+.126-side*.334) + mid*(knee-.154-side*.145)
            z += lower*lift + mid*(knee_z-1.84) + upper*(hip-3.02)
            x = x*1.26 + sway*(1-lower)
        else:
            if part == 'arm':
                # Increase the mass of the armored right shoulder and fist.
                distal = ramp(4.84-z, 0, 1.8)
                axis = side*(.57+.28*distal)
                bulk = 1.83 if side < 0 else 1.24
                x = axis*1.39+(x-axis)*bulk
                f = .18+(f-.18)*bulk*(1-.36*distal)
                z -= .16*distal if side < 0 else 0
                swing = -.36*side*cos(a-.18) if walking else .04*breath
                elbow = ramp(4.12-z, 0, .3)*(.12+.38*windup)
                f, z = rotate(f-.15, z-4, elbow)
                # Counter-rotate the arms during the forward torso fold so
                # the gauntlet strikes down instead of swinging behind him.
                pitch = swing + 2.34*windup + .98*impact - .24*kneel
                f, z = rotate(f-.04, z-.73, pitch)
                f, z = f+.19, z+4.73
            elif part == 'head':
                # Undo the Walker's diagonal skull cant, then spread the two
                # outermost temple rings into swept-back horns. Both UV halves
                # share the same transformation at their seam.
                unit = 5.95/1230
                tilt = .22
                rise = (z-(1054+82*tilt)*unit-tilt*(x-f))/(1+2*tilt**2)
                x += tilt*rise
                f -= tilt*rise
                z = 1054*unit+rise
                temple = ramp(abs(x), .18, .26)*ramp(rise, .46, .56)
                crest = ramp(rise, .59, .72)
                x = 1.43*x + (.21 if x > 0 else -.21)*temple
                f = .43 + 1.12*(f-.43) - .19*temple
                z += .41*temple + .24*crest
                f, z = rotate(f-.4, z-5.12, .47*windup+.4*impact+.05*breath)
                f, z = f+.4, z+5.12
            else:
                chest = ramp(z, 3.14, 4.5)
                x *= 1.23+.29*chest
                f *= 1+.38*chest
            f, z = rotate(f, z-3.02, -lean)
            z += hip
            x += sway

        # The knees buckle before the body falls sideways onto the large arm.
        if topple:
            x, z = rotate(x, z-hip, topple*pi/2)
            fallen.append((f, x, z))
        else:
            yield 16*scale*f, 16*scale*x, 16*scale*max(0, z)
    if fallen:
        floor = min(z for _, _, z in fallen)
        for f, x, z in fallen:
            yield 16*scale*f, 16*scale*x, 16*scale*(z-floor)
