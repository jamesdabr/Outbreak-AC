"""Local Stalker encounter. Reuse the Walker topology with a separate quadruped rig."""
from math import atan2, cos, pi, sin, sqrt

# Non-looping clips reach their last key at the end of the encounter phase.
CLIPS = [('watch', 'idle', 10, 0), ('crawl', 'run', 32, 4.5),
         ('coil', 'crouch idle', 26, 0), ('leap', 'jump', 38, 0),
         ('pin', 'attack', 25, 0), ('stagger', 'pain', 12, 0),
         ('fall', 'death', 24, 0)]


def uv(name, part, side, rear, u, v):
    axis = 937 if rear else 318
    if part == 'arm':
        # Narrow the UVs around the wrist, then follow the outside talon.
        direction = -side if rear else side
        d = direction*(u-axis)
        if v >= 574:
            center = {574: 252, 582: 252, 603: 253, 631: 266,
                      663: 271, 686: 266, 690: 260}.get(v)
            if center:
                source = {574: 257, 582: 258, 603: 257, 631: 267,
                          663: 270, 686: 259, 690: 251}[v]
                d = center + .55*(d-source)
            else:
                d -= 5
        elif v > 351:
            d = d*.98
        u = axis + direction*d
    elif part == 'torso':
        u = axis + (u-axis)*.91
    elif part == 'head':
        u += 4 if rear else -2
    return u/1254, v/1254


def sat(t):
    return min(1, max(0, t))


def pose(vertices, phase, stride, clip):
    a = phase*2*pi
    t = min(1, phase*24/23)
    coil = t*t if clip == 'coil' else 0
    leap = sin(pi*t) if clip == 'leap' else 0
    pin = .8+.2*cos(a) if clip == 'pin' else 0
    slump = (1-t)**.5 if clip == 'stagger' else 0
    fall = sat(t*1.6)**2 if clip == 'fall' else 0
    breath = (.09*cos(2*a) if stride else .055*sin(a))*(1-fall)
    hip = 1.56 + breath - .56*coil - .4*slump - 1.12*fall
    shoulder = 2.15 - breath - .93*coil + .38*pin - 1.03*slump - 1.66*fall
    rear = -.86 - .42*coil
    front = rear + sqrt(max(.1, 1.85**2-(shoulder-hip)**2))
    sway = (.095 if stride else .04)*sin(a)
    joints = {}
    for side in (-1, 1):
        for arm in (False, True):
            # Opposite hand and foot plant together. Each support travels
            # backward at ground speed until the airborne half of the cycle.
            p = (phase + (.5 if arm == (side > 0) else 0)) % 1
            swing = max(0, 2*p-1)
            travel = stride*(.25-p+swing*swing*(3-2*swing)) if stride else .19*side
            lift = .4*sin(pi*swing)**2 if stride else 0
            base, height = (front, shoulder) if arm else (rear, hip)
            end = base + travel + (.41+1.46*leap+.98*pin if arm else -.51-1.27*leap)
            foot = lift + (.38+1.77*leap+1.52*pin if arm else .53+.56*leap)
            length = 1.24 if arm else 1.23
            dx, dz = end-base, height-foot
            bend = sqrt(max(0, length**2/max(.01, dx*dx+dz*dz)-.25))*(1-fall)
            if arm:
                bend = -bend
            joints[side,arm] = (base, height, base+.5*dx+dz*bend,
                                height-.5*dz+dx*bend, end, foot)

    for f, x, z, part, side in vertices:
        if part in ('arm', 'leg', 'boot'):
            arm = part == 'arm'
            base, height, mid, joint_z, end, foot = joints[side,arm]
            top, hinge, bottom = (4.74, 3.95, 2.98) if arm else (3.02, 1.84, .53)
            upper = sat((z-hinge)/(top-hinge))
            lower = 1 if part == 'boot' else sat((hinge-z)/(hinge-bottom))
            center = 1-upper-lower
            if part == 'boot':
                f += end+.126-.334*side
                z += foot-bottom
            else:
                # Rotate cross sections perpendicular to each bone. Blend the
                # two directions at the hinge and level the ankle at the boot.
                upper_angle = atan2(mid-base, height-joint_z)
                lower_angle = atan2(end-mid, joint_z-foot)
                blend = sat(.5+(hinge-z)*1.7)
                angle = upper_angle*(1-blend) + lower_angle*blend
                angle *= sat((z-bottom)*2.8)
                radius = f
                f = base*upper+mid*center+end*lower+radius*cos(angle)
                z = height*upper+joint_z*center+foot*lower+radius*sin(angle)+min(0,z-bottom)
                if arm:
                    x += side*(.31*lower+.42*center)
                    if z < foot and lower == 1:
                        f += (foot-z)*.7
                else:
                    x += side*(.35*center+.08*lower)
        elif part == 'torso':
            # Rotate the rib cage about the pelvis. The skull counter-rotates
            # at the neck so the eyes remain trained on the target.
            c, s = (shoulder-hip)/1.85, (front-rear)/1.85
            f -= .2*sat((z-3)/1.75)
            f, z = rear + (z-3)*s + f*c, hip + (z-3)*c - f*s
        else:
            f += front+.12
            z += shoulder-5.16-.12*pin-.25*fall
        yield 16*f, 16*(x+sway), 16*max(0, z)
