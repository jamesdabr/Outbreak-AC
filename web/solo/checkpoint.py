"""Build the first Blackwood site, including spawn, extraction and routing data."""
import gzip
import struct

# North is decreasing y. Coordinates are feet on the 1024-square world grid.
EXIT = (512, 456, 0)
SQUADS = [(512, 572, 0), (450, 550, 56), (574, 550, 304), (448, 442, 135)]
STARTS = [[(x+dx, y+dy, 0) for dx, dy in [(0,0), (-5,4), (5,4), (0,8)]]
          for x, y, _ in SQUADS]


def layout():
    def array(values):
        return '{' + ', '.join(map(str, values)) + '}'
    starts = array(array(array(p) for p in group) for group in STARTS)
    return (f'static const point checkpoint_starts[4][4] = {starts};\n'
            f'static const int checkpoint_yaw[] = {array(yaw for _, _, yaw in SQUADS)};\n'
            f'static const point checkpoint_exit = {array(EXIT)};\n')


# Cell materials. The indices in the geometry match the emitted map config.
TEXTURES = [
    'makke/rock.jpg', 'craig_fortune/terrain/grass_lush1.jpg',
    'DigitalFlux/dirty_asphalt_02.jpg', 'DigitalFlux/dirt_pebbles_01.jpg',
    'makke/concrete.jpg', 'noctua/metal/zinc03.jpg', 'makke/01-CMU.jpg',
    'craig_fortune/crates/light_weathered.jpg', 'makke/black.jpg',
    'noctua/metal/metbgr02.jpg', 'makke/rock.jpg',
    'outbreak/paint.png', 'outbreak/hazard.png', 'outbreak/white.png',
    'outbreak/exit.png', 'outbreak/cab.png', 'outbreak/hood.png', 'outbreak/canvas.png',
]
SKY, GRASS, ROAD, DIRT, CONCRETE, TIN, BLOCK, CRATE, BLACK, OLIVE, ROCK, YELLOW, STRIPE, WHITE, SIGN, CAB, HOOD, CANVAS = range(len(TEXTURES))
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
        x, y, _ = EXIT
        self.rect(503, 467, 18, 4, ROAD, ceiling=16, upper=SKY)
        self.rect(504, 468, 16, 2, ROAD, 0, TIN, 12, TIN, SIGN)
        for dx in (-10, 8):
            self.rect(x+dx, y+12, 2, 2, TIN, 15, STRIPE, 16, SKY, SKY)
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
        for group, (_, _, yaw) in zip(STARTS, SQUADS):
            for sx, sy, _ in group:
                self.entity(sx, sy, 5, 2, yaw*10, 100)

    def encode(self):
        header = bytearray(980)
        struct.pack_into('<4s4i', header, 0, b'ACMP', 10, 980, 10, len(self.entities))
        title = b'Blackwood | Military checkpoint A'
        header[20:20+len(title)] = title
        header[148:916] = bytes(range(256))*3
        struct.pack_into('<i4B4i', header, 916, -10000, 40, 80, 100, 255, 1, 0x777d81, 0, 0)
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
        points = [EXIT[:2]]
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
        for x, y, _ in [EXIT, *(p for group in STARTS for p in group)]:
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
