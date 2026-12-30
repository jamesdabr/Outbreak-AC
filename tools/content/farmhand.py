"""Build Blackwood Walker models from the animated Farmhand rig."""
from importlib import import_module
from math import cos, pi, sin, sqrt
from .catalog import INFECTED, PREDATORS, ROOT, WALKERS
import shutil
from struct import pack


# Width, height and torso depth vary visually. All use the same movement
# distances, ground plane and collision body.
VARIANTS = {name: spec['scale'] for name, spec in WALKERS.items()}

# Animation name, engine channel, frames per second and travel per cycle.
# AC's slow locomotion channel is called "crouch walk" even for custom models.
CLIPS = [('idle', 'idle', 8, 0), ('shamble', 'crouch walk', 15, 3.6), ('pursue', 'run', 24, 5.2),
         ('pivot', 'mapmodel', 24, 0), ('swipe', 'attack', 30, 0),
         ('collapse', 'death', 24, 0),
         # Same planted stride, 1.6x and 2x cadence. See solo::gait.
         ('wounded', 'pain', 38.4, 5.2), ('critical', 'jump', 48, 5.2),
         # 24 frames over the Walker's 900 ms pull onto cover.
         ('climb', 'land', 26.667, 0)]
FRAMES = 24


def leg_pose(side, phase, stride, hip, pivot, climb=False):
    """Plant each sole for half a cycle, then solve the bent knee in the sagittal plane."""
    t = (phase + (.5 if side < 0 else 0)) % 1
    ankle, lift = .25*side, 0
    if climb:
        # Brace one boot against the face and bring the leading knee up first.
        t = max(0, min(1, (phase-(.16 if side>0 else .39))/.6))
        tuck = sin(pi*t)**2
        ankle += (.48 if side>0 else .6)*tuck
        lift = (1.2 if side>0 else .66)*tuck
    elif pivot:
        lift = .16*max(0, -sin(2*pi*t))**2
    elif stride:
        ankle = stride*(.25-t)
        if t > .5:
            swing = 2*t-1
            ankle += stride*swing*swing*(3-2*swing)
            lift = (.31 if side > 0 else .15)*sin(pi*swing)**2
    height = hip - (.53+lift)
    # Midpoint plus the perpendicular to the hip-to-ankle vector. Each
    # segment is 1.38 units long. The knee always bends toward the front.
    bend = sqrt(max(0, 1.38**2/(height*height+ankle*ankle)-.25))
    return ankle, lift, ankle*.5+height*bend, hip-height*.5+ankle*bend


def pose(vertices, phase, stride, pivot=False, swipe=False, injury=0, climb=False):
    a = phase*2*pi
    strike = sin(pi*phase)**2 if swipe else 0
    walking = stride > 0 or pivot
    fast = stride > 4
    hip = 3.02 + (-.09*cos(2*a)+.035*sin(a) if walking else .018*sin(a))
    sway = (.10 if walking else .034)*sin(a)
    breath = .04*sin(a) + .014*sin(2*a)
    lean = (.22 if fast else .09 if walking else 0) + breath + .28*strike
    twist = (.12 if walking else .025)*cos(a)
    if climb:
        pull = sin(pi*phase)**2
        hip -= .29*pull
        lean += .33*pull
    legs = {side: leg_pose(side, phase, stride, hip, pivot, climb) for side in (-1, 1)}

    for f, x, z, part, side in vertices:
        if part in ('leg', 'boot'):
            ankle, lift, knee, knee_z = legs[side]
            # Deform the two segments along their center lines. The boot
            # undergoes only translation, so the sole stays flat on contact.
            upper = min(1, max(0, (z-1.84)/(3.02-1.84)))
            lower = 1 if part == 'boot' else min(1, max(0, (1.84-z)/1.31))
            mid = 1-upper-lower
            f += lower*(ankle+.126-side*.334) + mid*(knee-.154-side*.145)
            z += lower*lift + mid*(knee_z-1.84) + upper*(hip-3.02)
            x += sway*(1-lower)
        else:
            if part == 'arm':
                # Oppose each planted leg with a shoulder swing. The bent
                # forearm trails the shoulder and reaches higher in pursuit.
                reach = .26 + .06*injury if fast else .08
                swing = side*cos(a-.2)*(.37 + .09*injury if fast else .24 if walking else .045)
                elbow = max(0, min(1, (4.1-z)/.26))*(reach+.05*sin(a-.45))
                if climb:
                    # Reach for the lip, flex at the elbow and pull the
                    # shoulders over the lip as the simulation lifts the body.
                    t = max(0, min(1, (phase-(.04 if side<0 else 0))/.95))
                    grip = sin(pi*min(1, t/.16)/2)**2 * min(1, max(0, (.55-t)/.39))
                    reach += 1.27*grip - .49*pull
                    elbow += max(0, min(1, (4.1-z)/.26))*.57*pull
                f, z = rotate(f, z, .14, 4.01, elbow)
                f, z = rotate(f, z, .17, 4.72, reach-swing + strike*(1.1 if side > 0 else .55))
            if part == 'head':
                f, z = rotate(f, z, .4, 5.1, -.10+.065*sin(2*a-.6))
                x += .045*sin(a+.6)*(z-5.1)
            weight = min(1, max(0, (z-3)/1.7)) if part != 'arm' else 1
            f += lean*weight + twist*x*weight
            x += sway*(1+weight*.75)
            z += hip-3.02 + breath*weight
            if injury:
                # Pitch from the hips, keeping the feet planted and gaze ahead.
                if part == 'head':
                    f, z = rotate(f, z, .4, 5.1, .08*injury)
                f, z = rotate(f, z, 0, hip, -.12*injury)
        yield (16*f, 16*x, 16*z)


def collapse(vertices, t):
    """Buckle at the knees, tip backwards and settle on the ground."""
    def smooth(x):
        u = max(0, min(1, x))
        return u*u*(3-2*u)

    bend = smooth(t/.42) - smooth((t-.45)/.36)
    fall = smooth((t-.12)/.69)
    impact = max(0, sin(pi*(t-.81)/.19)) if t > .81 else 0
    angle = fall*pi/2 - .055*impact
    points = []
    for (f, x, z), (_, _, _, part, side) in zip(pose(vertices, 0, 0), vertices):
        f, x, z = f/16, x/16, z/16
        if part == 'arm':
            f, z = rotate(f, z, .17, 4.72, .44*bend - .24*fall)
            x += side*max(0, 4.72-z)*.28*fall
        # Rotate each joint about its parent, blending the knee seam.
        if part not in ('leg', 'boot'):
            f, z = rotate(f, z, 0, 3.02, -1.1*bend)
        f, z = rotate(f, z, .55, 1.78, 1.28*bend*smooth((z-1.45)/.65))
        f, z = rotate(f, z, 0, .5, angle-.42*bend)
        points.append((f, x, z))
    floor = min(z for _, _, z in points)
    return [(16*f, 16*x, 16*(z-floor)) for f, x, z in points]


def rotate(f, z, pivot, height, angle):
    c, s = cos(angle), sin(angle)
    return (pivot+(f-pivot)*c-(z-height)*s, height+(f-pivot)*s+(z-height)*c)




def rig(name):
    if name == 'crawler' or name in PREDATORS:
        return import_module((f'{__package__}.' if __package__ else '') + name)
    return None


def skin_path(name):
    if name == 'crawler':
        name = INFECTED['crawlerSkin']
    return ROOT / 'assets/zombies' / (name + '.png')


def build(folder, variant='farmhand'):
    folder.mkdir(parents=True, exist_ok=True)
    skin = 'skin.png'
    if variant == 'crawler':
        skin = '../' + INFECTED['crawlerSkin'] + '/skin.png'
    else:
        shutil.copyfile(skin_path(variant), folder / skin)
    config = ['md3load tris.md3', 'md3skin body ' + skin, 'mdlscale 100', 'mdlcullface 0']
    custom = rig(variant)
    for i, (_, channel, fps, _) in enumerate(custom.CLIPS if custom else CLIPS):
        config.append(f'md3anim "{channel}" {i*FRAMES} {FRAMES} {fps}')
    (folder / 'md3.cfg').write_text('\n'.join(config)+'\n')
    (folder / 'tris.md3').write_bytes(mesh(variant))
    config[1] = 'md3skin body ../' + skin
    # Apex always uses the original mesh. Other predators stay one tier closer.
    levels = 1 if variant == 'apex' else 3 if variant in PREDATORS else 4
    for level in range(1, levels):
        sub = folder / f'lod{level}'
        sub.mkdir(exist_ok=True)
        (sub / 'md3.cfg').write_text('\n'.join(config)+'\n')
        (sub / 'tris.md3').write_bytes(mesh(variant, level))


# Retain joints, shoulders, crown and ground contact on the original rig.
# Each pair gives half-ring segments and the source rows to keep.
DETAIL = {
    'torso': [(6, (0,1,2,3,4,5,7,9,10,12)), (4, (0,2,3,5,8,10,12)), (3, (0,3,5,10,12))],
    'head': [(6, (0,1,3,4,5,7,8,10)), (4, (0,2,5,7,10)), (2, (0,3,6,10))],
    'arm': [(4, (0,1,2,3,5,6,7,8,10)), (3, (0,2,5,7,8,10)), (2, (0,2,5,10))],
    'hand': [(4, (0,1,3,5)), (2, (0,1,5)), (2, (0,5))],
    'leg': [(4, (0,1,2,3,4,5,6,8,10,11)), (3, (0,2,4,5,6,8,11)), (2, (0,2,5,8,11))],
    'boot': [(4, (0,1,2,3,5)), (2, (0,3,5)), (2, (0,5))],
}


def mesh(variant='farmhand', level=0):
    custom = rig(variant)
    width, height, torso_depth = (.97, 1, .88) if variant == 'stalker' else VARIANTS.get(variant, (1, 1, 1))
    remap = None
    if custom:
        remap = custom.uv
    elif WALKERS[variant]['uv'] != 'farmhand':
        group = WALKERS[variant]['uv']
        package = f'{__package__}.' if __package__ else ''
        remap = import_module(f'{package}walkers.{group}').uv

    # Each closed section has two UV islands. Split vertices at the side seams
    # so front and back can share the same positions without interpolating UVs.
    xyz, uv, faces = [], [], []
    scale = 5.95 / 1230

    def section(rows, side=1, steps=7, part="torso"):
        # Row units are atlas pixels: height down from crown image edge, front
        # center, half-width, depth radius, offset toward camera, posed lateral
        # offset, rear center and rear half-width. Mirror paired limbs.
        if level:
            # Hand and thumb use the arm's deformation and skin mapping.
            shape = part
            if part == "arm":
                if len(rows) == 3:  # thumb
                    return
                if len(rows) == 6:
                    shape = 'hand'
            steps, keep = DETAIL[shape][level-1]
            rows = [rows[index] for index in keep]
        first = len(xyz)
        stride = steps + 1
        for rear in (False, True):
            for j, (y, u, w, depth, forward, offset, back, bw) in enumerate(rows):
                for k in range(stride):
                    angle = pi * (k / steps - .5)
                    t, r = sin(angle), cos(angle)
                    x = side * (offset + t*w)
                    z = 1236-y
                    f = forward + (-r if rear else r)*depth
                    if part == "head":
                        # Protruding bridge, brow and chin, with a tilted skull.
                        if not rear:
                            f += {75: 6, 91: 9, 108: 18, 119: 8, 153: 4}.get(y, 0)*r**18
                        x -= (170-y)*.22
                        z += t*w*.22
                        # Tip the face forward about the base of the skull.
                        f, z = (f + (170-y)*.22, z - (f-82)*.22 - 12)
                    elif y < 500:
                        z += x*.105 * min(1, (500-y)/180)
                    if 440 <= y <= 700 and offset >= 145:
                        # Give the forearms volume independent of the flat UV width.
                        x += side*t*6
                    # Shape clothing around the torso before animation. Leave
                    # the leg and foot travel alone to preserve ground contact.
                    if part == "torso":
                        f *= torso_depth
                    if variant == 'stalker' and part in ('arm', 'leg'):
                        # Preserve the unposed ring radius for articulated limbs.
                        f -= forward
                        z = 1236-y
                    xyz.append((f*scale, x*scale*width, z*scale, part, side))
                    # Keep the UV seam inside the opaque edge of the atlas.
                    # The rear hairline starts below the front of the scalp.
                    edge = t - (.24 if part == "head" else .16)*t**5
                    s = back-side*edge*bw if rear else u+side*edge*w
                    v = y
                    if part == "head":
                        v = max(y, 40 if rear else 32)
                    elif part == "boot":
                        v = min(y, 1224)
                    elif part == "arm" and y > 600:
                        v = min(y, 690)
                    coord = remap(variant, part, side, rear, s, v) if remap else (s/1254, v/1254)
                    if not all(0 <= value <= 1 for value in coord):
                        raise ValueError(f'{variant} {part} UV outside the skin at {coord}')
                    uv.append(coord)
                    if j and k:
                        d = len(xyz)-1
                        a, b, c = d-stride-1, d-stride, d-1
                        if rear != (side < 0):
                            a, d = d, a
                        faces.extend(((a,b,c), (c,b,d)))
        # Cap each half separately. A triangle spanning the two UV islands
        # would sample the transparent strip between the front and back.
        for j in (0, len(rows)-1):
            for rear in (False, True):
                base = first + (j + rear*len(rows))*stride
                for k in range(1, steps):
                    a, b = base+k, base+k+1
                    if rear ^ (side < 0) ^ (j == 0):
                        a, b = b, a
                    faces.append((base, a, b))

    # Hips, belt, rib cage, shoulders, neck. The upper body leans forward.
    section([
        (165,318,29,36,81,-7,937,30), (199,318,48,52,66,-5,937,50),
        (234,318,101,76,49,-4,937,101), (266,318,119,86,36,-4,937,115),
        (332,318,104,88,22,-2,937,104), (401,318,98,78,13,0,937,96),
        (458,318,107,83,4,0,937,104), (490,318,101,78,1,0,937,101),
        (529,318,107,84,0,0,937,104), (584,318,116,90,-4,0,937,115),
        (628,318,119,80,-5,0,937,122), (672,318,87,51,0,0,937,88), (687,318,32,23,0,0,937,32)
    ], steps=10)
    section([
        (22,315,9,14,86,0,937,12), (30,315,34,46,86,0,937,34),
        (54,315,53,70,87,0,937,53), (75,315,58,76,90,0,937,59),
        (91,315,59,72,93,0,937,58), (108,315,58,71,94,0,937,56),
        (119,315,51,68,94,0,937,50), (136,315,43,58,101,0,937,46),
        (153,315,34,52,105,0,937,38), (166,315,28,37,107,0,937,30),
        (181,317,28,34,84,0,937,29)
    ], steps=12, part="head")
    for side in (-1, 1):
        def limb(rows, part="arm"):
            section([(y, 318+side*u, w, depth, f+side*shift, offset, 937-side*u, w)
                     for y,u,w,depth,f,shift,offset in rows], side, steps=6, part=part)

        # Upper arms and rolled cuffs to dropped wrists.
        limb([
            (234,103,10,22,43,0,99), (257,118,23,48,39,0,112),
            (295,136,30,49,28,0,128), (351,152,33,44,17,8,137),
            (389,172,32,37,18,14,145), (419,189,37,45,25,20,150),
            (441,194,31,41,36,26,152), (460,205,20,32,46,31,153),
            (494,221,22,29,68,38,158), (543,244,15,20,104,52,165),
            (582,258,14,17,133,66,171)
        ])
        limb([
            (574,257,12,16,125,64,171), (603,257,19,23,146,72,174),
            (631,267,15,23,157,73,175), (663,270,11,14,162,74,173),
            (686,259,8,10,177,74,164), (699,251,4,5,188,74,155)
        ])
        limb([(604,249,6,10,156,70,163), (632,239,6,9,173,71,150),
              (657,231,4,6,173,71,146)])
        # Bent knees and one foot dragging behind the hips.
        limb([
            (560,61,47,67,0,1,59), (611,64,56,77,0,5,60),
            (675,71,63,73,6,10,64), (735,79,60,66,15,17,69),
            (805,89,51,54,27,24,74), (855,96,46,52,32,30,80),
            (902,100,47,49,14,43,87), (960,106,48,54,-8,52,91),
            (1018,112,53,52,-22,63,95), (1069,118,44,45,-26,68,98),
            (1109,121,49,49,-26,69,99), (1128,124,31,41,-26,69,100)
        ], "leg")
        limb([
            (1104,119,26,36,-26,69,100), (1143,119,26,43,-23,69,100),
            (1179,126,28,57,-7,69,103), (1206,132,36,80,17,69,107),
            (1225,133,41,84,18,69,108), (1236,133,39,82,18,69,108)
        ], "boot")

    # MD3 v15, multiple frames and one surface. AC reads positions in 1/64 units
    # and swaps the forward and lateral axes on import.
    assert len(xyz) <= 4096 and len(faces) <= 8192
    frames, verts = bytearray(), bytearray()
    clips = custom.CLIPS if custom else CLIPS
    count = FRAMES*len(clips)
    for name, _, _, stride in clips:
        injury = {"wounded": 1, "critical": 2}.get(name, 0)
        for i in range(FRAMES):
            posed = (custom.pose(xyz, i/FRAMES, stride, name) if custom
                     else collapse(xyz, i/(FRAMES-1)) if name == "collapse"
                     else pose(xyz, i/FRAMES, stride, name == "pivot", name == "swipe", injury, name == "climb"))
            points = [(f, x, z*height) for f, x, z in posed]
            axes = list(zip(*points))
            frames.extend(pack('<10f16s', *map(min, axes), *map(max, axes), 0, 0, 48, 64,
                               f'{name}{i:02}'.encode()))
            for pos in points:
                verts.extend(pack('<3hH', *(round(v*64) for v in pos), 0))
    tex = b''.join(pack('<2f', *st) for st in uv)
    triangles = b''.join(pack('<3i', *tri) for tri in faces)
    st = 108 + len(triangles)
    end = st + len(tex) + len(verts)
    surface = pack('<4s64s10i', b'IDP3', b'body', 0, count, 0, len(xyz), len(faces),
                   108, st, st, st+len(tex), end)
    start = 108 + len(frames)
    header = pack('<4si64s9i', b'IDP3', 15, variant.encode(), 0, count, 0, 1, 0, 108, start, start, start+end)
    return header + frames + surface + triangles + tex + verts
