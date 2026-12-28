"""Common infected. Articulate a prone body on the existing farmhand atlas."""
from math import cos, sin, pi

CLIPS = [('breathe', 'idle', 9, 0), ('drag', 'run', 24, 3.5),
         ('lunge', 'crouch walk', 42, 4.3), ('grab', 'attack', 26, 0),
         ('hit', 'pain', 48, 0), ('drop', 'jump', 28, 0), ('die', 'death', 24, 0)]


def uv(name, part, side, rear, u, v):
    return u/1254, v/1254


def pose(vertices, phase, stride, clip):
    t = phase*24/23
    angle = phase*2*pi
    reach = sin(pi*t)**2 if clip == 'grab' else 0
    recoil = sin(pi*t) if clip == 'hit' else 0
    fall = t*t*(3-2*t) if clip == 'die' else 0
    prone = min(1, t*1.25)**2 if clip == 'drop' else 1
    lift = .08*cos(2*angle) if stride else .03*sin(angle)
    chest = .62 + lift + .2*reach - .36*fall
    # Hips trail the shoulders. Alternating hands stay planted for half
    # a cycle and swing back through the air during the other half.
    points = []
    for f, x, z, part, side in vertices:
        forward = z-4.35
        height = .42 - f*.8
        if part in ('leg','boot'):
            # Remove the standing rig's asymmetric knee and boot offsets.
            height += (.15+.14*side)*min(1,max(0,3-z)) - (.28-.19*side)*min(1,max(0,1.84-z)/1.31)
            x += side*.13*(3-z) + .08*sin(angle+side*z)
            height += .09*sin(z+angle)*min(1,stride)
        elif part == 'arm':
            p = (phase + (.5 if side < 0 else 0)) % 1
            swing = max(0,2*p-1)
            pull = stride*(.25-p+swing*swing*(3-2*swing))
            u = min(1,max(0,(4.78-z)/2.07))
            bend = sin(pi*u)
            depth = f-(.18+(.62+.34*side)*u**2)
            forward = .35 + u*(1.35+pull+.63*reach-.52*fall) - .36*bend + .76*depth
            height = .37+chest*(1-u)-.24*u + .38*u*sin(pi*swing)**2*min(1,stride) - depth*.7
            x += side*(.47*bend+.1*u)
        elif part == 'head':
            forward = .94+(z-5.36)*.48+.88*(f-.45)-.12*recoil
            height = .38+chest+(z-5.36)*.94-.35*(f-.45)-.15*fall
        else:
            height += chest*min(1,max(0,(z-3)/1.72))
        if clip == 'drop':
            # Rotate around the hips before the forearms catch the torso.
            a = prone*pi/2
            forward = f*cos(a)+forward*sin(a)
            height = z*cos(a)+height*sin(a)
        points.append((forward, x, height))
    floor = min(p[2] for p in points)
    for f,x,z in points:
        yield 16*f,16*x,16*(z-floor)
