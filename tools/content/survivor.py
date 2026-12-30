"""Bake synchronized third-person poses into the private solo pack only."""
import math
import shutil
import struct

# The player and weapon MD2s share a coordinate system and frame numbering.
# Each non-looping action uses 24 intervals, scaled to the gameplay timer.
CHANNELS = ("gun reload", "gun throw", "trigger", "gun idle", "gun shoot")
STEPS = 24


def read(data, header, frame):
    offset = header[14] + frame * header[4]
    transform = struct.unpack_from("<6f", data, offset)
    return [tuple(data[offset+40+4*i+j]*transform[j] + transform[3+j] for j in range(3))
            for i in range(header[6])]


def encode(points, name, normals):
    low = tuple(map(min, zip(*points)))
    scale = tuple(max(.00001, (max(axis)-base)/255) for axis, base in zip(zip(*points), low))
    result = bytearray(struct.pack("<6f16s", *scale, *low, name.encode()))
    for point, normal in zip(points, normals):
        result.extend(round((value-base)/step) for value, base, step in zip(point, low, scale))
        result.append(normal)
    return result


def ease(t):
    t = min(1, max(0, t))
    return t*t*(3-2*t)


def pitch(point, pivot, angle):
    x, y, z = point
    a, _, b = pivot
    c, s = math.cos(angle), math.sin(angle)
    return a + (x-a)*c - (z-b)*s, y, b + (x-a)*s + (z-b)*c


def action_pose(clip, t, standing, crouched, body):
    # Stock MD2 arm groups. The right hand and held weapon follow one arc.
    kneel = (ease(t*6)*ease((1-t)*6) if clip == 'trigger' else
             1-ease(t) if clip == "gun idle" else 0)
    lower = ease(t*2)*ease((1-t)*2)
    work = ease(t*5)*ease((1-t)*5)
    reach = ease((t-.16)*5)*ease((.76-t)*5)
    for i, (up, down) in enumerate(zip(standing, crouched)):
        pt = tuple(a+(b-a)*kneel for a, b in zip(up, down))
        left = body and (200 <= i <= 227 or 235 <= i <= 239)
        right = body and (228 <= i <= 234 or i >= 240)
        if not (left or right or not body):
            yield pt
            continue
        if clip == 'gun reload':
            # Lift and cant the weapon, pull the support hand down and reseat.
            pt = pitch(pt, (2, 0, 12), .32*work)
            if left:
                x, y, z = pt
                weight = ease((standing[i][0]-2)/7)
                pt = x-4*reach*weight, y+4*reach*weight, z-12*reach*weight
        elif clip == 'gun shoot':
            # Raise the grenade with the throwing arm and pull the pin away.
            lift = ease(t*8)
            pt = pitch(pt, (-7, 0, 17), .48*lift)
            if left:
                x, y, z = pt
                pull = ease((t-.08)*6)*ease((standing[i][0]-2)/7)
                pt = x-3*pull, y+4*pull, z-5*pull
        elif clip == 'gun throw':
            pt = pitch(pt, (0 if left else -7, 0, 17), -.9*lower)
        elif clip == 'trigger':
            pulse = math.sin(t*math.pi*10)
            pt = pitch(pt, (-1, 0, 6), kneel*(-.65+.12*pulse))
        yield pt


def carry(points, pose, kind, side):
    # Attach relative to the back and hip so equipment follows gait and crouch.
    bx, by, bz = pose[0]
    shoulder = pose[12][2]
    spine = min(pose[i][0] for i in (2, 32, 33, 38))
    hip = pose[1 if side > 0 else 44]
    for x, y, z in points:
        if kind in ('assault','sniper','shotgun'):
            along = x-10
            # Lay the barrel diagonally across the back, with the two
            # possible sling positions offset from one another.
            cross = z-11
            yield (spine-2+(y+6)*.7, by+side*3+.48*along-.877*cross,
                   (bz+shoulder)/2+.877*along+.48*cross)
        elif kind == 'pistol':
            yield hip[0]+(z-12), hip[1]+side*2+(y+7)*.6, hip[2]+1-(x-12)
        else:
            yield bx-3+(x-11), by+2-(y+5), bz+4-(z-9)*.8


def unmask(data, h):
    """Recess only the stock filter cap and jaw in the head's local frame.

    Keep the original quantization, timing, UVs, normals and head tag vertices
    (95, 97 and 77) untouched, even in the crouch and death clips.
    """
    result = bytearray(data)
    for frame in range(h[10]):
        start = h[14] + frame*h[4] + 40
        for axis in range(3):
            def coord(i):
                return data[start + 4*i + axis]
            forward = coord(77) - coord(93) + .15*(coord(98) - coord(120))
            for vertex, amount in ((101,.11), (102,.14), (103,.13), (104,.14), (105,.11),
                                   (107,.08), (72,.065), (85,.065), (73,.03), (74,.03)):
                result[start + 4*vertex + axis] = max(0, min(255, round(coord(vertex)-forward*amount)))
    return bytes(result)


def preview(models):
    """Extract just the idle pose for the locker, with the game's MD2 UV seams."""
    def mesh(folder):
        data = (models/folder/'tris.md2').read_bytes()
        h = struct.unpack_from('<17i', data)
        if folder == 'playermodels':
            data = unmask(data, h)
        pose = read(data, h, 0)
        vertices, indices = {}, []
        offset = h[15]
        while count := struct.unpack_from('<i', data, offset)[0]:
            offset += 4
            strip = []
            for _ in range(abs(count)):
                u, v, raw = struct.unpack_from('<ffi', data, offset)
                offset += 12
                strip.append(vertices.setdefault((raw, u, v), len(vertices)))
            for i in range(len(strip)-2):
                a, b, c = strip[i:i+3]
                indices.extend((strip[0], b, c) if count < 0 else (a, c, b) if i % 2 else (a, b, c))
        if len(indices) != h[8]*3:
            raise ValueError(f'Unexpected preview geometry for {folder}')

        def positions(points):
            return [round(x, 3) for raw, _, _ in vertices for x in points[raw]]
        result = dict(xyz=positions(pose), uv=[round(t, 6) for _, u, v in vertices for t in (u, v)],
                      indices=indices)
        return pose, result, positions

    pose, body, _ = mesh('playermodels')
    idle, rifle, positions = mesh('weapons/assault/world')
    rifle['slung'] = positions(list(carry(idle, pose, 'assault', 1)))
    return dict(body=body, rifle=rifle)


def write(folder, data, h, frames):
    h = list(h)
    frames = b''.join(frames)
    old_end = h[14]+h[4]*h[10]
    delta = len(frames)-(old_end-h[14])
    h[10] = len(frames)//h[4]
    h[15] += delta
    h[16] += delta
    (folder/'tris.md2').write_bytes(struct.pack('<17i', *h)+data[68:h[14]]+frames+data[old_end:])
    if h[10] == 1:
        return
    with (folder/'md2.cfg').open('a') as cfg:
        for i, name in enumerate(CHANNELS):
            cfg.write(f'\nmd2anim "{name}" {198+i*(STEPS+1)} {STEPS+1} 0\n')


def build(models):
    for name, count in [('playermodels', 280), ('assault', 122), ('sniper', 131), ('shotgun', 110), ('pistol', 64), ('knife', 39), ('grenade', 54)]:
        body = name == 'playermodels'
        folder = models/name if body else models/'weapons'/name/'world'
        data = (folder/'tris.md2').read_bytes()
        h = struct.unpack_from('<17i', data)
        if h[6] != count or h[10] != 198 or h[4] != 40+4*count:
            raise ValueError(f'Unexpected solo animation rig for {name}')
        if body:
            data = unmask(data, h)
        normals = data[h[14]+43:h[14]+h[4]:4]
        idle, crouched = read(data, h, 0), read(data, h, 135)
        extra = [list(action_pose(clip, step/STEPS, idle, crouched, body))
                 for clip in CHANNELS for step in range(STEPS+1)]
        frames = [data[h[14]:h[14]+198*h[4]]]
        frames.extend(encode(pose, f'action{i}', normals) for i, pose in enumerate(extra))
        write(folder, data, h, frames)
        if body:
            poses = [read(data, h, i) for i in range(198)] + extra
            continue
        if name == 'grenade':
            continue  # The engine already supplies pickup and projectile models.
        if name != 'knife':
            # The stock world mesh is in hand space. Center it on its side
            # for pickups instead of floating at the model's chest height.
            dest = models/'outbreak'/('ground_'+name)
            dest.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(folder/'skin.jpg', dest/'skin.jpg')
            (dest/'md2.cfg').write_text('mdlscale 155\n')
            xs, ys, zs = zip(*idle)
            mx, mz = (min(xs)+max(xs))/2, (min(zs)+max(zs))/2
            floor = min(ys)
            ground = [(x-mx, mz-z, y-floor+.8) for x, y, z in idle]
            write(dest, data, h, [encode(ground, 'ground', normals)])
        for side in ([1] if name == 'knife' else [-1, 1]):
            label = 'rifle' if name == 'assault' else name
            suffix = 'left' if side < 0 else 'right'
            dest = models/'outbreak'/('belt' if name == 'knife' else f'{label}_{suffix}')
            dest.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(folder/'skin.jpg', dest/'skin.jpg')
            (dest/'md2.cfg').write_text('mdlscale 155\nmdltrans 2 2 24\n')
            write(dest, data, h, [encode(list(carry(idle, pose, name, side)), f'carry{i}', normals)
                                  for i, pose in enumerate(poses)])
