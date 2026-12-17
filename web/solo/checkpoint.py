"""Build the connected Blackwood extraction sites, including spawn, extraction and routing data."""
import gzip
import struct

# North is decreasing y. Coordinates are feet on the 1024-square world grid.
EXITS = [(512, 456, 0), (320, 504, 0), (704, 504, 0)]
WALKS = [(512, 572, 0), (320, 556, 0), (704, 556, 0)]
SQUADS = [(272, 450, 135), (368, 550, 315), (650, 450, 135), (760, 550, 315)]
STARTS = [[(x+dx, y+dy, 0) for dx, dy in [(0,0), (-5,4), (5,4), (0,8)]]
          for x, y, _ in SQUADS]


def layout():
    def array(values):
        return '{' + ', '.join(map(str, values)) + '}'
    starts = array(array(array(p) for p in group) for group in STARTS)
    return (f'static const point checkpoint_starts[4][4] = {starts};\n'
            f'static const int checkpoint_yaw[] = {array(yaw for _, _, yaw in SQUADS)};\n'
            f'static const point checkpoint_exits[] = {array(array(p) for p in EXITS)};\n'
            f'static const point walkthrough_starts[] = {array(array(p) for p in WALKS)};\n')


# Cell materials. The indices in the geometry match the emitted map config.
TEXTURES = [
    'makke/rock.jpg', 'craig_fortune/terrain/grass_lush1.jpg',
    'DigitalFlux/dirty_asphalt_02.jpg', 'DigitalFlux/dirt_pebbles_01.jpg',
    'makke/concrete.jpg', 'noctua/metal/zinc03.jpg', 'makke/01-CMU.jpg',
    'craig_fortune/crates/light_weathered.jpg', 'makke/black.jpg',
    'noctua/metal/metbgr02.jpg', 'makke/rock.jpg',
    'outbreak/paint.png', 'outbreak/hazard.png', 'outbreak/white.png',
    'outbreak/exit.png', 'outbreak/cab.png', 'outbreak/hood.png', 'outbreak/canvas.png',
    'outbreak/exit_b.png', 'outbreak/exit_c.png', 'outbreak/red.png', 'outbreak/medical.png',
    'outbreak/freight.png', 'outbreak/steelblue.png', 'outbreak/coach.png',
]
SKY, GRASS, ROAD, DIRT, CONCRETE, TIN, BLOCK, CRATE, BLACK, OLIVE, ROCK, YELLOW, STRIPE, WHITE, SIGN, CAB, HOOD, CANVAS, SIGN_B, SIGN_C, RED, MEDICAL, FREIGHT, STEELBLUE, COACH = range(len(TEXTURES))
SIZE = 1024
BORDER = bytes((0, SKY, 0))
ENTITY = struct.Struct('<hhhhBBBBhbB')


def markings(folder):
    """Generate original tileable lane paint and a backlit gate panel."""
    import zlib

    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

    def tile(name, w, h, pixel):
        rows = bytearray()
        for y in range(h):
            rows.append(0)
            for x in range(w):
                shade = ((x*73 ^ y*89 ^ x*y*13) % 29) - 14
                rows.extend(max(0, min(255, v + shade)) for v in pixel(x, y))
        head = struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)
        (folder / (name + '.png')).write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', head)
            + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))

    gold, dark, white = (238, 171, 49), (38, 41, 40), (227, 226, 203)
    tile('paint', 64, 64, lambda x, y: gold)
    tile('white', 64, 64, lambda x, y: white)
    tile('hazard', 128, 128, lambda x, y: gold if (x+y) % 64 < 32 else dark)
    glyphs = ['000010111010000', '111100111100111', '101101010101101',
              '111010010010111', '111010010010010', '000000000000000', '010101111101101']
    def panel(x, y):
        x = (x + 256) % 512
        if y < 6 or y >= 122:
            return gold
        col, row = (x-50)//15, (y-24)//16
        if 0 <= row < 5 and 0 <= col < 27 and col % 4 < 3 and glyphs[col//4][row*3 + col%4] == '1':
            return white
        return (25, 69, 63)
    tile('exit', 512, 128, panel)
    glyphs[-1] = '110101110101110'
    tile('exit_b', 512, 128, panel)
    glyphs[-1] = '111100100100111'
    tile('exit_c', 512, 128, panel)
    tile('red', 64, 64, lambda x, y: (181, 47, 37))
    def medical(x, y):
        # One six-point rescue emblem per wall, including on the taller shelters.
        dx, dy = abs(x-128), abs(y-368)
        if dx < 13 and dy < 64:
            return white
        if dx < 24 and dy < 83 or dx < 73 and abs(dy - dx*.58) < 24:
            return (24, 99, 135)
        return (180, 184, 169) if y < 470 else (32, 97, 120)
    tile('medical', 256, 512, medical)

    def ribbed(color):
        def paint(x, y):
            shade = -46 if y < 7 or y >= 248 or x % 32 < 7 else 21 if x % 32 < 10 else 0
            if 20 < x < 66 and 24 < y < 46:
                return white if y % 7 else dark
            return tuple(v + shade for v in color)
        return paint
    tile('freight', 256, 256, ribbed((156, 62, 40)))
    tile('steelblue', 256, 256, ribbed((50, 87, 104)))

    def coach(x, y):
        if y > 196:
            return (34, 37, 38) if (x-128)**2 + (y-218)**2 > 1000 else (87, 85, 78)
        if 38 <= y < 122 and 18 < x < 238:
            return (33, 49, 57) if x < 121 or x > 135 else dark
        if 135 < y < 161:
            return (206, 88, 32)
        return (176, 174, 153)
    tile('coach', 256, 256, coach)


    def cab(x, y):
        if 80 < y < 142 and 14 < x < 242 and abs(x-128) > 5:
            return (44, 60, 66) if x+y < 250 else (35, 50, 55)
        return (74, 82, 63)

    def hood(x, y):
        if 12 < y < 44:
            if 60 < x < 196:
                return (29, 35, 32) if x % 14 < 10 else (94, 99, 81)
            if 15 < x < 46 or 210 < x < 241:
                return (242, 224, 172)
        if y > 105 and (x < 35 or x > 220):
            return dark
        return (55, 61, 49) if y < 60 else (40, 43, 39)
    tile('cab', 256, 256, cab)
    tile('hood', 256, 128, hood)
    tile('canvas', 128, 128, lambda x, y: (54, 58, 39) if x < 6 or y < 5 else (98, 104, 73))


class Site:
    def __init__(self):
        self.cells = {}
        self.entities = []
        self.blocked = set()

    def rect(self, x, y, w, h, surface, floor=0, wall=None, ceiling=32, roof=SKY, upper=None):
        wall = surface if wall is None else wall
        cell = struct.pack('<Bbb6B', 4, floor, ceiling, wall, surface, roof, 0,
                           wall if upper is None else upper, 0)
        for j in range(y, y+h):
            for i in range(x, x+w):
                self.cells[i, j] = cell

    def entity(self, x, y, z, kind, angle, a=0, b=0, c=0, pitch=0, roll=0):
        self.entities.append(ENTITY.pack(x, y, z, angle, kind, a, b, c, pitch, roll, 0))

    def model(self, x, y, index, yaw=0, up=0, radius=0, roll=0):
        self.entity(x, y, up, 10, yaw*10, index, up*5, roll=roll)
        if radius:
            for i in range(x-radius, x+radius+1):
                for j in range(y-radius, y+radius+1):
                    self.blocked.add((i, j))

    def light(self, x, y, height, radius, rgb):
        self.entity(x, y, height, 1, radius, *rgb)

    def cabin(self, x, y, material):
        # The AC grid has one open interval per cell. Cut two doors and a slit
        # through the raised perimeter, and lower the ceiling inside the shell.
        self.rect(x-1, y-1, 26, 26, DIRT, ceiling=14, upper=SKY)
        self.rect(x, y, 24, 24, TIN, 12, material, 14, SKY, SKY)
        self.rect(x+2, y+2, 20, 20, CONCRETE, 0, material, 10, TIN, TIN)
        for dy in (0, 22):
            self.rect(x+8, y+dy, 8, 2, CONCRETE, 0, material, 8, TIN, material)
        for dx in (0, 22):
            self.rect(x+dx, y+8, 2, 8, CONCRETE, 3, material, 7, TIN, material)
        self.rect(x+3, y+3, 4, 5, CRATE, 4, CRATE, 10, TIN)
        self.model(x+18, y+5, 34, radius=1)
        self.light(x+12, y+11, 8, 17, (180, 153, 105))
        self.entity(x+12, y+12, 1, 6, 0)
        self.entity(x+17, y+17, 1, 4, 0)

    def truck(self, x, y):
        # Stepped cargo body, recessed cab glazing and wheel wells.
        self.rect(x, y, 8, 18, CANVAS, 7)
        self.rect(x, y+12, 8, 6, OLIVE, 6, CAB)
        self.rect(x, y+17, 8, 3, OLIVE, 4, HOOD)
        for dx in (0, 7):
            for dy in (2, 7, 15):
                self.rect(x+dx*9//7-1, y+dy, 1, 3, BLACK, 3)

    def barrier(self, x, y, width):
        self.rect(x, y, width, 3, CONCRETE, 3, STRIPE)
        self.model(x+width+1, y+3, 173)

    def district(self, left, width, surface):
        self.rect(left, 432, width, 144, surface)
        for i in range(8):
            height = 11-i
            for x in (left+i, left+width-1-i):
                self.rect(x, 432, 1, 144, GRASS, height, ROCK)
            for y in (432+i, 575-i):
                self.rect(left, y, width, 1, GRASS, height, ROCK)

    def sign(self, x, y, material):
        # A sixteen-unit panel spans a passable lane. The sky lip prevents tiling.
        self.rect(x-9, y-1, 18, 4, ROAD, ceiling=16, upper=SKY)
        self.rect(x-8, y, 16, 2, ROAD, 0, TIN, 12, TIN, material)
        for dx in (-10, 8):
            self.rect(x+dx, y, 2, 2, TIN, 15, STRIPE, 16, SKY, SKY)

    def helipad(self):
        self.district(248, 144, GRASS)
        x, y, _ = EXITS[1]
        self.rect(310, 440, 20, 128, ROAD)
        self.rect(276, 498, 100, 12, DIRT)
        for cx in (272, 344):
            self.cabin(cx, 468, WHITE)
            self.rect(cx, 490, 8, 2, TIN, 12, MEDICAL, 14, SKY, SKY)
            self.rect(cx+16, 490, 8, 2, TIN, 12, MEDICAL, 14, SKY, SKY)
            self.light(cx+12, 494, 7, 13, (105, 97, 89))
        # Painted landing circle and a central H. Only the four-unit center extracts.
        self.rect(x-20, y-20, 40, 40, CONCRETE)
        for dx in range(-20, 20):
            for dy in range(-20, 20):
                r2 = (dx+.5)**2 + (dy+.5)**2
                if 14**2 <= r2 < 16**2:
                    self.rect(x+dx, y+dy, 1, 1, WHITE)
        for dx in (-6, 3):
            self.rect(x+dx, y-9, 3, 18, WHITE)
        self.rect(x-3, y-2, 6, 4, WHITE)
        for dx in (-18, 17):
            for dy in (-18, 17):
                self.rect(x+dx, y+dy, 2, 2, RED, 1)
                self.light(x+dx, y+dy, 2, 8, (193, 42, 24))
        self.sign(x, 478, SIGN_B)
        for tx, ty in [(288, 524), (344, 512)]:
            self.truck(tx, ty)
            self.rect(tx, ty, 8, 12, WHITE, 8, MEDICAL)
            self.rect(tx, ty+17, 8, 1, RED, 6, CAB)
            self.rect(tx, ty+18, 8, 2, WHITE, 4, HOOD)
        for cx, cy in [(268, 516), (354, 536), (360, 462), (280, 550)]:
            self.rect(cx, cy, 6, 5, CRATE, 4)
            self.rect(cx+6, cy, 4, 4, CRATE, 2)
        for tx, ty in [(261, 470), (264, 536), (288, 446), (373, 498), (378, 526), (339, 557)]:
            self.model(tx, ty, 117)
            self.model(tx+3, ty+3, 170)
        for lx in (306, 334):
            self.model(lx, 532, 7, 90 if lx < x else 270)
            self.light(lx, 532, 10, 22, (102, 123, 145))
        self.model(340, 459, 153)
        self.light(x, y, 5, 13, (76, 122, 113))

    def railway(self):
        self.district(624, 160, DIRT)
        x, y, _ = EXITS[2]
        # Flush rails and sleepers leave the center crossing open to pedestrians.
        for track in (480, 520):
            self.rect(632, track-6, 144, 12, ROAD)
            for sx in range(632, 776, 4):
                self.rect(sx, track-5, 2, 10, OLIVE)
            for dy in (-4, 3):
                self.rect(632, track+dy, 144, 1, TIN)
            for sx in (640, 672, 720, 752):
                self.rect(sx, track-4, 24, 8, TIN, 8, COACH)
                self.rect(sx+1, track-3, 22, 6, TIN, 9)
                self.rect(sx-2, track-1, 2, 2, BLACK, 2)
        self.rect(656, 492, 104, 20, CONCRETE)
        for sy in (492, 511):
            self.rect(656, sy, 104, 1, YELLOW)
        self.rect(x-5, y-5, 10, 10, STRIPE)
        self.rect(x-4, y-4, 8, 8, CONCRETE)
        self.sign(x, 492, SIGN_C)
        self.light(x, y, 6, 16, (85, 153, 119))
        # The freight shed has a drive-through loading bay and two side aisles.
        self.rect(677, 441, 54, 30, ROAD, ceiling=16, upper=SKY)
        self.rect(678, 442, 52, 28, TIN, 14, STEELBLUE, 16, SKY, SKY)
        self.rect(680, 444, 48, 24, CONCRETE, 0, BLOCK, 12, TIN, TIN)
        for sy in (442, 468):
            self.rect(696, sy, 16, 2, CONCRETE, 0, STRIPE, 10, TIN, STRIPE)
        for sx in (688, 720):
            self.rect(sx-3, 454, 6, 6, CRATE, 5, CRATE, 12, TIN)
            self.light(sx, 450, 10, 22, (160, 125, 80))
            self.entity(sx, 464, 1, 4, 0)
        self.cabin(742, 444, BLOCK)
        for cx, cy, finish in [(640, 496, FREIGHT), (668, 500, STEELBLUE), (728, 496, FREIGHT),
                               (640, 536, STEELBLUE), (672, 548, FREIGHT), (718, 540, STEELBLUE),
                               (748, 532, FREIGHT), (660, 458, FREIGHT)]:
            self.rect(cx, cy, 20, 8, finish, 8)
            self.rect(cx, cy, 1, 8, TIN, 8)
            self.rect(cx+19, cy, 1, 8, TIN, 8)
        for sx in (664, 716, 754):
            self.model(sx, 510, 7, 180)
            self.light(sx, 510, 11, 18, (184, 113, 48))

    def links(self):
        # Cut two passes through each embankment after placing the three sites.
        for left, right in [(384, 440), (584, 632)]:
            for center in (468, 540):
                self.rect(left, center-12, right-left, 24, GRASS)
                self.rect(left-6, center-8, right-left+12, 16, ROAD if center == 540 else DIRT)
                if center == 540:
                    for x in range(left, right, 12):
                        self.rect(x, center, 6, 1, YELLOW)
                for x in (left+10, right-10):
                    self.model(x, center-10, 170)
                    self.model(x, center+10, 170)
                for edge in (center-12, center+12):
                    self.rect(left, edge, right-left, 1, GRASS, 6, ROCK)

    def build(self):
        self.rect(432, 424, 160, 176, GRASS)
        # Embankments catch the edge of the play area, with recessed flank trails.
        for i in range(8):
            h = 11-i
            self.rect(432+i, 424, 1, 176, GRASS, h, ROCK)
            self.rect(591-i, 424, 1, 176, GRASS, h, ROCK)
            self.rect(432, 424+i, 160, 1, GRASS, h, ROCK)
            self.rect(432, 599-i, 160, 1, GRASS, h, ROCK)
        for x in (456, 560):
            self.rect(x, 456, 8, 120, DIRT)
        self.rect(456, 452, 112, 8, DIRT)
        self.rect(456, 540, 112, 8, DIRT)
        self.rect(492, 432, 40, 160, DIRT)
        self.rect(496, 432, 32, 160, ROAD)
        for x in (497, 526):
            self.rect(x, 432, 1, 160, WHITE)
        for y in range(472, 590, 12):
            self.rect(511, y, 1, 6, YELLOW)
        for x in (462, 538):
            self.cabin(x, 480, CANVAS if x == 462 else BLOCK)
        self.truck(496, 518)
        self.truck(528, 506)
        for x, y, w in [(499, 542, 8), (516, 518, 9), (492, 492, 13), (519, 492, 13),
                        (472, 462, 13), (539, 462, 13), (505, 438, 14)]:
            self.barrier(x, y, w)
        for x, y in [(468, 516), (548, 520), (454, 474), (565, 498), (476, 560),
                     (542, 558), (480, 442), (548, 442), (450, 524), (570, 524)]:
            self.rect(x, y, 6, 6, CRATE, 5)
            self.rect(x+6, y+2, 4, 4, CRATE, 3)
        for x in (488, 536):
            self.rect(x-4, 452, 8, 8, CONCRETE, 3)
            self.model(x, 456, 129)
            self.light(x, 456, 17, 26, (82, 64, 39))
        # Extraction center and overhead gantry. The road remains passable below.
        x, y, _ = EXITS[0]
        self.sign(x, y+12, SIGN)
        self.rect(x-5, y-5, 10, 10, YELLOW)
        self.rect(x-4, y-4, 8, 8, CONCRETE)
        self.light(x, y, 6, 16, (91, 216, 149))
        for x in (500, 524):
            for y in (463, 486, 552):
                self.model(x, y, 7, 90 if x < 512 else 270)
                self.light(x, y, 11, 23, (93, 79, 50))
        for x in (501, 523):
            for y in range(472, 486, 4):
                self.model(x, y, 173)
        for x in (470, 493, 530, 555):
            self.model(x, 432, 117, x%360)
        for x in (462, 478, 546, 562):
            self.model(x, 436, 15)
        for x, y in [(445, 470), (579, 465), (446, 510), (580, 512),
                     (461, 573), (562, 577), (474, 537), (543, 537)]:
            self.model(x, y, 118 if y == 537 else 117, (x*19)%360)
            for dx, dy in [(3, 2), (-2, 4), (3, -4)]:
                self.model(x+dx, y+dy, 170, (y*5)%360)
        for x in (490, 534):
            # Stock roadblock has no collision hull. CLIP uses fifths of a unit.
            self.entity(x, 474, 0, 15, 0, 20, 5, 15)
            self.blocked.update((i, j) for i in range(x-4, x+4) for j in (473, 474))
            self.model(x, 474, 11)
            self.model(x, 474, 47, 180, 3)
        for x, y in [(474, 509), (550, 509), (474, 474), (550, 474)]:
            self.model(x+6, y, 34, radius=1)
        self.helipad()
        self.railway()
        self.links()
        for group, (_, _, yaw) in zip(STARTS, SQUADS):
            for sx, sy, _ in group:
                self.entity(sx, sy, 5, 2, yaw*10, 100)

    def encode(self):
        header = bytearray(980)
        struct.pack_into('<4s4i', header, 0, b'ACMP', 10, 980, 10, len(self.entities))
        title = b'Blackwood | Gate, helipad and railway yard'
        header[20:20+len(title)] = title
        header[148:916] = bytes(range(256))*3
        struct.pack_into('<i4B4i', header, 916, -10000, 40, 80, 100, 255, 2, 0x777d81, 0, 0)
        data = header + b''.join(self.entities)
        last, repeat = None, 0
        for y in range(SIZE):
            for x in range(SIZE):
                cell = self.cells.get((x, y), BORDER)
                if cell == last and repeat < 255:
                    repeat += 1
                else:
                    if repeat:
                        data.extend((255, repeat))
                    data.extend(cell)
                    last, repeat = cell, 0
        if repeat:
            data.extend((255, repeat))
        return gzip.compress(data, mtime=0)

    def routes(self):
        # Keep a two-unit clearance envelope along the entire edge, including
        # doorways. Flood from extraction so patrol goals cannot be isolated.
        def safe(x, y):
            return all((i, j) not in self.blocked and self.cells.get((i, j), BORDER)[1] == 0
                       for i in range(x-2, x+2) for j in range(y-2, y+2))
        step = 6
        points = [EXITS[0][:2]]
        ids = {points[0]: 0}
        graph = []
        for x, y in points:
            edges = []
            for dx, dy in [(0, 1), (0, -1), (1, 0), (-1, 0)]:
                if all(safe(x+dx*i, y+dy*i) for i in range(1, step+1)):
                    p = x+dx*step, y+dy*step
                    if p not in ids:
                        ids[p] = len(points)
                        points.append(p)
                    edges.append(ids[p])
            graph.append(edges)
        for anchor in EXITS:
            if anchor[:2] not in ids:
                raise ValueError(f'Exit off the navigation graph at {anchor}')
        for x, y, _ in [*EXITS, *WALKS, *(p for group in STARTS for p in group)]:
            if not safe(x, y) or min((x-i)**2+(y-j)**2 for i, j in points) > step**2:
                raise ValueError(f'Unreachable checkpoint anchor at {x}, {y}')
        return [(x, y, 2) for x, y in points], graph


def generate(folder):
    site = Site()
    site.build()
    (folder.parent / 'textures/outbreak').mkdir(exist_ok=True)
    markings(folder.parent / 'textures/outbreak')
    (folder / 'blackwood_checkpoint.cgz').write_bytes(site.encode())
    settings = ['mapsoundreset', 'texturereset', 'loadsky "steini/steini4"',
                'fog 210', 'fogcolour 0xb4bec0']
    settings.extend(f'texture 0 "{name}"' for name in TEXTURES)
    (folder / 'blackwood_checkpoint.cfg').write_text('\n'.join(settings) + '\n')
    return site.routes()
