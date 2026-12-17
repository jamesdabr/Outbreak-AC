"""Build the connected Blackwood extraction sites, including spawn, extraction and routing data."""
import gzip
import struct

# North is decreasing y. Coordinates are feet on the 1024-square world grid.
EXITS = [(512, 456, 0), (320, 504, 0), (704, 504, 0)]
WALKS = [(512, 572, 0), (320, 556, 0), (704, 556, 0)]
DISTRICTS = ("Cedar Heights", "North Orchard", "Blackwood Dairy", "Motor Works")
SQUADS = [(144, 144, 148), (880, 144, 212), (144, 880, 32), (880, 880, 328)]
WALKS.extend((x, y, 0) for x, y, _ in SQUADS)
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
    'craig_fortune/terrain/Grass_mossy.jpg', 'craig_fortune/terrain/Grass_parched.jpg',
]
SKY, GRASS, ROAD, DIRT, CONCRETE, TIN, BLOCK, CRATE, BLACK, OLIVE, ROCK, YELLOW, STRIPE, WHITE, SIGN, CAB, HOOD, CANVAS, SIGN_B, SIGN_C, RED, MEDICAL, FREIGHT, STEELBLUE, COACH, MOSS, STUBBLE = range(len(TEXTURES))
BOARD = len(TEXTURES)
TEXTURES.extend(f"outbreak/district{i}.png" for i in range(len(DISTRICTS)))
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


    # Fixed-width road lettering. The north lots face the opposite side of
    # the world-space texture, so reverse their samples for approaching players.
    font = dict(zip('ACDEHIKMNORSTWY BGL', (
        '25755', '34443', '65556', '74647', '55755', '72227', '55655', '57755',
        '57555', '25552', '65655', '34216', '72222', '55575', '55222', '00000', '65656', '34753', '44447')))
    for index, name in enumerate(DISTRICTS):
        lines = name.upper().split()
        def board(x, y):
            u = ((511-x if index < 2 else x)+256) % 512
            if min(u, 511-u, y, 255-y) < 8:
                return gold
            line = lines[y//128]
            col, row = (u - (256-(len(line)*4-1)*7))//14, (y%128-20)//18
            if 0 <= col < len(line)*4 and 0 <= row < 5 and col%4 < 3:
                if int(font[line[col//4]][row]) & (4 >> (col%4)):
                    return white
            return [(27, 77, 66), (91, 77, 34), (39, 72, 94), (105, 52, 35)][index]
        tile(f'district{index}', 512, 256, board)


class Site:
    def __init__(self):
        self.cells = [[BORDER] * SIZE for _ in range(SIZE)]
        self.entities = []
        self.blocked = set()

    def rect(self, x, y, w, h, surface, floor=0, wall=None, ceiling=32, roof=SKY, upper=None):
        wall = surface if wall is None else wall
        cell = struct.pack('<Bbb6B', 4, floor, ceiling, wall, surface, roof, 0,
                           wall if upper is None else upper, 0)
        if not (0 <= x <= x+w <= SIZE and 0 <= y <= y+h <= SIZE):
            raise ValueError('Geometry outside Blackwood')
        row = [cell] * w
        for j in range(y, y+h):
            self.cells[j][x:x+w] = row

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

    def ridge(self, x, y, rx, ry, height):
        # Broad, terraced contours. The outer skirt is traversable, the rocky
        # crest breaks sight lines and leaves a choice of routes around it.
        for level in range(1, height+1):
            sx, sy = rx-level*2, ry-level*2
            for dy in range(-sy, sy+1):
                width = int(sx * (1-(dy/sy)**2)**.5)
                self.rect(x-width, y+dy, 2*width+1, 1, MOSS, level, ROCK)

    def road(self, path, width=20, surface=ROAD):
        # Sweep shoulders first so neighboring samples cannot erase lane paint.
        half = width//2
        for (x, y), (tx, ty) in zip(path, path[1:]):
            n = max(abs(tx-x), abs(ty-y))
            vertical = abs(ty-y) >= abs(tx-x)
            for i in range(n+1):
                cx, cy = x+round((tx-x)*i/n), y+round((ty-y)*i/n)
                def stripe(offset, span, texture):
                    if vertical:
                        self.rect(cx+offset, cy, span, 1, texture)
                    else:
                        self.rect(cx, cy+offset, 1, span, texture)
                stripe(-half-3, width+6, DIRT)
                stripe(-half, width, surface)
                if surface == ROAD:
                    for edge in (-half+1, half-2):
                        stripe(edge, 1, WHITE)
                    if i % 16 < 7:
                        stripe(0, 1, YELLOW)
        for x, y in path[1:-1]:
            self.rect(x-half, y-half, width, width, surface)

    def landscape(self):
        self.rect(16, 16, 992, 992, GRASS)
        # A high perimeter hides the engine boundary. Leave the native solid rim.
        for level in range(12):
            inset = 16+level*3
            for edge in (inset, SIZE-inset-3):
                self.rect(inset, edge, SIZE-inset*2, 3, MOSS, 16-level, ROCK)
                self.rect(edge, inset, 3, SIZE-inset*2, MOSS, 16-level, ROCK)
        # Green belts separate future building plots without boxing in the spawns.
        for x in (105, 919):
            for y in (310, 496, 714):
                self.ridge(x, y, 49, 77, 11)
        for x in (364, 660):
            for y in (112, 912):
                self.ridge(x, y, 86, 43, 10)
        for x in (414, 609):
            for y in (374, 649):
                self.ridge(x, y, 48, 41, 8)
        for x, y in [(268, 208), (756, 208), (268, 816), (756, 816)]:
            self.ridge(x, y, 44, 52, 9)

        # District surfaces and street blocks reserve footprints for later buildings.
        self.rect(84, 84, 152, 96, CONCRETE)
        for x in (104, 184):
            for y in (94, 142):
                self.rect(x, y, 36, 30, GRASS)
        for x in range(796, 956, 18):
            self.rect(x, 86, 8, 182, MOSS)
        for y in range(752, 948, 22):
            self.rect(80, y, 144, 12, STUBBLE)
        self.rect(790, 770, 150, 166, ROAD)
        for y in range(792, 928, 12):
            for x in (796, 902):
                self.rect(x, y, 32, 1, WHITE)
        for y in (176, 746):
            for x in (422, 548):
                self.rect(x, y, 54, 86, CONCRETE)
                self.rect(x+5, y+6, 44, 74, GRASS if y == 176 else DIRT)
        # Secondary roads form a bypass on each side of the central highway.
        for flip in (False, True):
            def mirror(path):
                return [(SIZE-x if flip else x, y) for x, y in path]
            self.road(mirror([(144, 144), (144, 320), (176, 396), (176, 628),
                              (144, 704), (144, 880)]), 14, ROAD if flip else DIRT)
            for y in (144, 880):
                self.road(mirror([(144, y), (320, y), (320, 320 if y == 144 else 704)]), 14, DIRT)
        for y, cross in [(144, 320), (880, 704)]:
            for x, inward in ((144, 256), (880, 768)):
                self.road([(x, y), (inward, cross)])
            self.road([(144, cross), (880, cross)])
        self.road([(512, 80), (512, 944)], 32)
        for y in (320, 704):
            for x in (144, 256, 320, 512, 704, 768, 880):
                w = 32 if x == 512 else 20
                self.rect(x-w//2, y-10, w, 20, ROAD)
        for index, (x, y, yaw) in enumerate(SQUADS):
            self.rect(x-14, y-14, 28, 28, ROAD)
            # Offset cover leaves the team clear of the road and each other.
            dx, dy = (1 if x < 512 else -1), (1 if y < 512 else -1)
            for side in (-1, 1):
                cx, cy = x+dx*(32+side*20), y+dy*(32-side*20)
                self.rect(cx-6, cy-4, 12, 8, CRATE, 5)
                self.model(cx, cy, 34, up=0)
            sx, sy = x+dx*48, y+dy*36
            self.rect(sx-8, sy, 16, 2, TIN, 8, BOARD+index)
            for px in (sx-9, sx+8):
                self.rect(px, sy, 1, 2, TIN, 8)
            self.model(x-12*dx, y+10*dy, 7, yaw)
            self.light(x, y, 10, 26, (108, 94, 75))

        # Distinct silhouettes mark each district and the two civic plots.
        for x, y, model in [(102, 128, 7), (226, 114, 7), (914, 192, 117), (914, 242, 117),
                            (96, 792, 153), (918, 814, 153), (448, 204, 7), (576, 798, 7)]:
            self.model(x, y, model)
        for x in (96, 226, 802, 926):
            for y in (254, 414, 586, 756):
                self.model(x, y, 117)
                self.model(x+6, y+5, 170)
        for x in (286, 738):
            for y in (294, 730):
                self.model(x, y, 7)
                self.light(x, y, 12, 22, (91, 88, 67))
        for x in (208, 816):
            for y in (366, 662):
                self.rect(x-8, y-6, 16, 12, CANVAS if x < 512 else STEELBLUE, 8)
        for x, y in [(842, 794), (858, 794), (830, 904), (170, 904), (86, 830)]:
            self.rect(x, y, 16, 8, FREIGHT if x > 512 else CRATE, 5)

    def approaches(self):
        # Reopen the original site perimeters, stopping before the first props.
        for x in (320, 512, 704):
            width = 32 if x == 512 else 20
            for y, end in ((331, 431 if x == 512 else 439),
                           (592 if x == 512 else 568, 693)):
                self.road([(x, y), (x, end)], width)
        self.road([(176, 504), (276, 504)], 14, DIRT)
        self.road([(756, 506), (848, 506)], 10, DIRT)
        # Additional footpaths break up the rock banks away from the main entrances.
        for x in (280, 372, 460, 564, 648, 736):
            top, bottom = (424, 600) if 432 < x < 592 else (432, 576)
            self.road([(x, top-16), (x, top+8)], 10, DIRT)
            self.road([(x, bottom-8), (x, bottom+16)], 10, DIRT)

    def build(self):
        self.landscape()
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
        self.approaches()
        for group, (_, _, yaw) in zip(STARTS, SQUADS):
            for sx, sy, _ in group:
                self.entity(sx, sy, 5, 2, yaw*10, 100)

    def overview(self):
        """Sample the built terrain so the map stays aligned with player coordinates."""
        parts = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">',
                 '<title>Blackwood • North up • 1,024 units</title>',
                 '<rect width="1024" height="1024" fill="#11252a"/>']
        palette = {ROAD: '#737f83', WHITE: '#c6c9b6', YELLOW: '#efba5c',
                   GRASS: '#294b40', MOSS: '#1f4034', DIRT: '#827055',
                   CONCRETE: '#536362', STUBBLE: '#726a42', CRATE: '#bd935c'}
        paths = {}
        for y in range(16, 1008, 2):
            start, last = 16, None
            for x in range(16, 1010, 2):
                cell = self.cells[y][x]
                color = palette.get(cell[4], '#b0b8a9') if cell != BORDER else None
                if cell != BORDER and cell[1] and cell[4] == MOSS:
                    color = ['#395547', '#466253', '#536e59', '#62775f'][min(3, cell[1]//4)]
                if color != last:
                    if last:
                        paths.setdefault(last, []).append(f'M{start} {y+1}H{x}')
                    last, start = color, x
        for color, lines in paths.items():
            parts.append(f'<path stroke="{color}" stroke-width="2.1" d="{"".join(lines)}"/>')
        parts.append('<g fill="none" stroke="#d8f6dc" stroke-opacity=".13">')
        for k in range(64, SIZE, 64):
            parts.append(f'<path d="M{k} 16V1008M16 {k}H1008"/>')
        parts.append('</g><g font-family="system-ui,sans-serif" text-anchor="middle" font-weight="bold">')

        def label(x, y, text, color='#f3f4db'):
            w = len(text)*13+24
            parts.append(f'<rect x="{x-w/2}" y="{y-22}" width="{w}" height="34" rx="5" fill="#0d1c20" opacity=".92"/>'
                         f'<text x="{x}" y="{y+3}" fill="{color}" font-size="21">{text}</text>')

        for (x, y, _), name in zip(SQUADS, DISTRICTS):
            parts.append(f'<path d="M{x} {y-12}l12 12 -12 12 -12 -12Z" fill="#8fdafa" stroke="#142a34" stroke-width="3"/>')
            label(x, y-38 if y < 512 else y+50, name, '#8fdafa')
        for (x, y, _), name in zip(EXITS, ('A · Gate', 'B · Helipad', 'C · Rail yard')):
            parts.append(f'<circle cx="{x}" cy="{y}" r="12" fill="#c8fb76" stroke="#183f2b" stroke-width="4"/>')
            label(x, y+53, name, '#c8fb76')
        for x, y, text in [(512, 222, 'School grounds'), (512, 808, 'Market square'),
                           (124, 471, 'Pine trail'), (892, 471, 'Freight road'),
                           (512, 64, 'North ridge'), (512, 963, 'South woods')]:
            label(x, y, text)
        parts.append('<path fill="#effbd9" d="M966 31l-12 31 12-6 12 6Z"/>'
                     '<text x="966" y="86" fill="#effbd9" font-size="20">N</text></g></svg>')
        return ''.join(parts)

    def encode(self):
        header = bytearray(980)
        struct.pack_into('<4s4i', header, 0, b'ACMP', 10, 980, 10, len(self.entities))
        title = b'Blackwood | Gate, helipad and railway yard'
        header[20:20+len(title)] = title
        header[148:916] = bytes(range(256))*3
        struct.pack_into('<i4B4i', header, 916, -10000, 40, 80, 100, 255, 3, 0x777d81, 0, 0)
        data = header + b''.join(self.entities)
        last, repeat = None, 0
        for row in self.cells:
            for cell in row:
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
        # A byte mask keeps clearance checks cheap across the full grid.
        clear = [bytearray(cell[1] == 0 and cell != BORDER for cell in row) for row in self.cells]
        for x, y in self.blocked:
            clear[y][x] = 0

        def safe(x, y):
            return all(clear[j].find(b'\0', x-2, x+2) == -1 for j in range(y-2, y+2))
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


def generate(folder, overview):
    site = Site()
    site.build()
    overview.write_text(site.overview(), encoding="utf8")
    (folder.parent / 'textures/outbreak').mkdir(exist_ok=True)
    markings(folder.parent / 'textures/outbreak')
    (folder / 'blackwood_checkpoint.cgz').write_bytes(site.encode())
    settings = ['mapsoundreset', 'texturereset', 'loadsky "steini/steini4"',
                'fog 210', 'fogcolour 0xb4bec0']
    settings.extend(f'texture 0 "{name}"' for name in TEXTURES)
    (folder / 'blackwood_checkpoint.cfg').write_text('\n'.join(settings) + '\n')
    return site.routes()
