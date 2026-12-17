"""Build the original Blackwood farmhand as a single-frame Quake III mesh."""
from math import cos, pi, sin
from pathlib import Path
import shutil
from struct import pack


def build(folder):
    folder.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(Path(__file__).with_suffix('.png'), folder / 'skin.png')
    (folder / 'md3.cfg').write_text('md3load tris.md3\nmd3skin body skin.png\nmdlscale 100\nmdlcullface 0\n')
    (folder / 'tris.md3').write_bytes(mesh())


def mesh():
    # Each closed section has two UV islands. Split vertices at the side seams
    # so front and back can share the same positions without interpolating UVs.
    xyz, uv, faces = [], [], []
    scale = 16 * 5.95 / 1230

    def section(rows, side=1, steps=7, head=False):
        # Row units are atlas pixels: height down from crown image edge, front
        # center, half-width, depth radius, offset toward camera, posed lateral
        # offset, rear center and rear half-width. Mirror paired limbs.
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
                    if head:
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
                    xyz.append((f*scale, x*scale, z*scale))
                    s = back-side*t*bw if rear else u+side*t*w
                    uv.append((s/1254, y/1254))
                    if j and k:
                        d = len(xyz)-1
                        a, b, c = d-stride-1, d-stride, d-1
                        if rear != (side < 0):
                            a, d = d, a
                        faces.extend(((a,b,c), (c,b,d)))
        for j in (0, len(rows)-1):
            a = first+j*stride
            b = a+len(rows)*stride
            for k in range(steps):
                faces.extend(((a+k,b+k,a+k+1), (b+k,b+k+1,a+k+1)))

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
    ], steps=12, head=True)
    for side in (-1, 1):
        def limb(rows):
            section([(y, 318+side*u, w, depth, f+side*shift, offset, 937-side*u, w)
                     for y,u,w,depth,f,shift,offset in rows], side, steps=6)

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
        ])
        limb([
            (1104,119,26,36,-26,69,100), (1143,119,26,43,-23,69,100),
            (1179,126,28,57,-7,69,103), (1206,132,36,80,17,69,107),
            (1225,133,41,84,18,69,108), (1236,133,39,82,18,69,108)
        ])

    # MD3 v15, one frame and one surface. AC reads positions in 1/64 units
    # and swaps the forward and lateral axes on import.
    assert len(xyz) <= 4096 and len(faces) <= 8192
    verts = b''.join(pack('<3hH', *(round(v*64) for v in pos), 0) for pos in xyz)
    tex = b''.join(pack('<2f', *st) for st in uv)
    triangles = b''.join(pack('<3i', *tri) for tri in faces)
    st = 108 + len(triangles)
    end = st + len(tex) + len(verts)
    surface = pack('<4s64s10i', b'IDP3', b'body', 0, 1, 0, len(xyz), len(faces),
                   108, st, st, st+len(tex), end)
    axes = list(zip(*xyz))
    frame = pack('<10f16s', *map(min, axes), *map(max, axes), 0, 0, 48, 64, b'idle')
    header = pack('<4si64s9i', b'IDP3', 15, b'farmhand', 0, 1, 0, 1, 0, 108, 164, 164, 164+end)
    return header + frame + surface + triangles + tex + verts
