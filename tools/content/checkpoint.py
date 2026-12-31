"""Build the connected Blackwood extraction sites, including spawn, extraction and routing data."""
import gzip
import struct

from .checkpoint_loot import (ARMOUR, GRENADE, HEALTH, HELMET, PISTOL, RIFLE,
                              SHOTGUN, SNIPER, candidates)

# North is decreasing y. Coordinates are feet on the 1024-square world grid.
EXITS = [(512, 456, 0), (320, 504, 0), (704, 504, 0)]
# Public scavenging destinations, in north, south, west, east order.
HUBS = [(512, 270, 0), (512, 818, 0), (192, 504, 0), (840, 504, 0)]
# School, market, ranger station and freight depot. Each is paired with
# its nearby supply hub, with enough separation to lure a crowd away.
TERMINALS = [(440, 234, 0), (452, 792, 0), (206, 426, 0), (812, 426, 0)]
CACHE_LOAD = (RIFLE, ARMOUR, HEALTH, SNIPER, GRENADE, PISTOL)
CACHE_OFFSETS = [
    [(-6, -6), (0, -6), (6, -6), (-6, 0), (0, 0), (6, 0)],
    [(-6, -2), (0, -2), (6, -2), (-6, 4), (0, 4), (6, 4)],
    *[[(-4, -6), (2, -6), (8, -6), (-4, 0), (2, 0), (8, 0)]]*2,
    *[[(-6, -6), (0, -6), (6, -6), (-6, 0), (0, 0), (6, 0)]]*3,
]
WALKS = [(512, 572, 0), (320, 556, 0), (704, 556, 0)]
DISTRICTS = ("Cedar Heights", "North Orchard", "Blackwood Dairy", "Motor Works")
SQUADS = [(144, 144, 148), (880, 144, 212), (144, 880, 32), (880, 880, 328)]
WALKS.extend((x, y, 0) for x, y, _ in SQUADS)
# Tour cameras face north through the front entrances of the civic and bypass buildings.
WALKS.extend((x, y, 0) for x, y in [(440, 288), (578, 288), (452, 852), (206, 474), (812, 474)])
WALKS.extend([(176, 838, 0)] * 5)  # Three Walker views and two Stalker views.
# Screamer and Brute pairs, Apex at Highway Gate, Apex inspection and lineup.
WALKS.extend([(176, 838, 0)] * 4 + [(512, 478, 0)] + [(176, 838, 0)] * 2)
STARTS = [[(x+dx, y+dy, 0) for dx, dy in [(0,0), (-5,4), (5,4), (0,8)]]
          for x, y, _ in SQUADS]

# Independent pads on the connected six-unit navigation grid. Keep the original
# map, squad pads and pickups identical between the two Solo playlists.
ROGUE_STARTS = [(x, y, 0) for x, y in [
    (734, 72), (950, 126), (140, 144), (326, 156), (530, 162),
    (818, 204), (632, 264), (758, 342), (332, 342), (518, 354),
    (164, 378), (920, 396), (644, 420), (806, 498), (560, 546),
    (158, 546), (950, 564), (404, 564), (698, 606), (278, 618),
    (836, 642), (362, 726), (554, 738), (746, 750), (164, 750),
    (920, 762), (644, 840), (404, 864), (536, 930),
    (950, 936), (146, 948), (752, 948),
]]


def layout():
    from .town_layout import ORDERS, Placement

    def array(values):
        return '{' + ', '.join(map(str, values)) + '}'

    def starts(order):
        squads,rogues,walks,yaws = Placement(order).starts()
        return array([array(array(array(p) for p in group) for group in squads),
                      array(map(array,rogues)), array(map(array,walks)), array(yaws)])

    # Emit the same transformed coordinates used by the route and spawn checks.
    # Layout zero is the fixed town shared with online rooms.
    layouts = ',\n'.join(starts(order) for order in ORDERS)
    return (f'struct town_starts {{ point squads[4][4], rogue[{len(ROGUE_STARTS)}], walks[{len(WALKS)}]; int yaw[4]; }};\n'
            f'static const int town_count = {len(ORDERS)};\n'
            f'inline const town_starts &layout_for(int plan) {{\n'
            f'    static const town_starts layouts[town_count] = {{\n{layouts}\n}};\n'
            f'    return layouts[plan];\n}}\n'
            f'static const point checkpoint_exits[] = {array(array(p) for p in EXITS)};\n'
            f'static const point checkpoint_hubs[] = {array(array(p) for p in HUBS)};\n'
            f'static const point checkpoint_terminals[] = {array(array(p) for p in TERMINALS)};\n'
            f'static const unsigned char loot_limits[] = {array(limit for limit, _, _ in candidates())};\n'
            f'static const int cache_size = {len(CACHE_LOAD)}, cache_sites = {len(CACHE_OFFSETS)};\n')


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
BRICK, PLANK, TILE, TRIM, SHINGLE, SIDING, BARN, HAY, AWNING = range(len(TEXTURES), len(TEXTURES)+9)
TEXTURES.extend(['makke/11-Brick.jpg', 'makke/wood_01.jpg', 'makke/tiles.jpg',
                 'makke/concrete_trim.jpg', 'outbreak/shingle.png', 'outbreak/siding.png',
                 'outbreak/barn.png', 'outbreak/hay.png', 'outbreak/awning.png'])
SHOPS = ('SCHOOL', 'CLINIC', 'MARKET', 'GARAGE', 'DAIRY', 'DEPOT', 'RANGER', 'FRUIT')
SHOP = len(TEXTURES)
TEXTURES.extend(f'outbreak/shop{i}.png' for i in range(len(SHOPS)))
POST, BARRIER = len(TEXTURES), len(TEXTURES)+1
TEXTURES.extend(['outbreak/gantry.png', 'outbreak/barrier.png'])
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

    # Two-unit steel uprights, with reflective sleeves near the feet. Keep
    # the hazard paint below eye level so it doesn't obscure silhouettes.
    def gantry(x, y):
        if (x-10)**2 + (y%64-12)**2 < 10 or (x-53)**2 + (y%64-12)**2 < 10:
            return (147, 157, 147)
        if 408 <= y < 462:
            return gold if (x+y) % 64 < 30 else dark
        if 354 <= y < 365 or 44 <= y < 55:
            return white if 10 <= x < 54 else dark
        if y >= 476 or y%128 < 4 or x < 4 or x >= 60:
            return dark
        return (108, 119, 115) if x < 9 or x >= 55 else (61, 73, 72)
    tile('gantry', 64, 512, gantry)

    def barrier(x, y):
        if 49 <= y < 78:
            return gold if (x+y) % 64 < 32 else dark
        if y > 113 or x < 3:
            return (77, 79, 71)
        return (157, 155, 137) if y < 84 else (124, 125, 115)
    tile('barrier', 128, 128, barrier)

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


    font.update(P='65644', U='55557', F='74644')
    for index, word in enumerate(SHOPS):
        def lettering(x, y):
            # Boards are 16 units wide, mounted on a multiple of 16.
            if min(x, 511-x, y, 255-y) < 10:
                return gold
            col, row = (x-256+(len(word)*4-1)*10)//20, (y-48)//32
            if 0 <= col < len(word)*4 and 0 <= row < 5 and col%4 < 3:
                if int(font[word[col//4]][row]) & (4 >> (col%4)):
                    return white
            return [(34, 64, 77), (151, 45, 33), (32, 92, 65), (52, 66, 72)][index%4]
        tile(f'shop{index}', 512, 256, lettering)
    tile('shingle', 128, 128, lambda x, y: dark if y%16 < 2 or (x+16*(y//16))%32 < 2 else (85, 98, 99))
    tile('siding', 128, 128, lambda x, y: (99, 113, 113) if y%16 < 3 else (171, 189, 178))
    tile('barn', 128, 128, lambda x, y: (86, 38, 27) if x%16 < 3 else (154, 62, 43))
    tile('hay', 128, 128, lambda x, y: (96, 76, 45) if x%64 < 4 else (184-y%7*5, 145-y%7*4, 76))
    tile('awning', 128, 128, lambda x, y: white if x%64 < 32 else (169, 55, 33))


class Site:
    door_height = 8
    route_height = 0

    def __init__(self):
        self.cells = [[BORDER] * SIZE for _ in range(SIZE)]
        self.entities = []
        self.blocked = set()
        self.buildings = []
        self.outlines = {}
        self.trees = []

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
            self.rect(x+8, y+dy, 8, 2, CONCRETE, 0, material, self.door_height, TIN, material)
        for dx in (0, 22):
            self.rect(x+dx, y+8, 2, 8, CONCRETE, 3, material, 7, TIN, material)
        self.rect(x+3, y+3, 4, 5, CRATE, 4, CRATE, 10, TIN)
        self.model(x+18, y+5, 34, radius=1)
        self.light(x+12, y+11, 8, 17, (180, 153, 105))

    def truck(self, x, y):
        # Stepped cargo body, recessed cab glazing and wheel wells.
        self.rect(x, y, 8, 18, CANVAS, 7)
        self.rect(x, y+12, 8, 6, OLIVE, 6, CAB)
        self.rect(x, y+17, 8, 3, OLIVE, 4, HOOD)
        for dx in (0, 7):
            for dy in (2, 7, 15):
                self.rect(x+dx*9//7-1, y+dy, 1, 3, BLACK, 3)

    def barrier(self, x, y, width):
        self.rect(x, y, width, 3, CONCRETE, 3, BARRIER)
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
            self.rect(x+dx, y, 2, 2, TIN, 15, POST, 16, SKY, SKY)

    def loading_bay(self, x, y, rail=False):
        # Corner paint frames the evacuation flares and the clear boarding area.
        # The road runs north/south, the railway platform runs east/west.
        for dx in (-7, 6):
            for dy in (-7, 6):
                paint = YELLOW if rail else WHITE
                self.rect(x+dx, y+(-7 if dy < 0 else 3), 1, 4, paint)
                self.rect(x+(-7 if dx < 0 else 3), y+dy, 4, 1, paint)
        for side in (-1, 1):
            if rail:
                self.rect(x+side*9-1, y-6, 2, 12, STRIPE)
            else:
                for dy in (-5, -1, 3):
                    self.rect(x+side*10-1, y+dy, 2, 2, YELLOW)
                self.rect(x-5, y+side*9, 10, 1, WHITE)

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
        # Stagger triage screens outside the landing slab. Each shelter
        # breaks a long sight line and has a low wall to shoot over.
        for dx, dy in [(-25, 4), (21, -15)]:
            self.rect(x+dx, y+dy, 4, 12, TIN, 7, MEDICAL)
        self.rect(x-21, y+13, 10, 3, CONCRETE, 3, BARRIER)
        self.rect(x+11, y-15, 10, 3, CONCRETE, 3, BARRIER)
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
        self.loading_bay(x, y, rail=True)
        self.sign(x, 492, SIGN_C)
        # The coaches screen north and south. Break up the long platform
        # sight lines without closing either end or the central crossing.
        self.rect(x-20, y-10, 6, 8, FREIGHT, 7)
        self.rect(x-20, y-2, 3, 8, CONCRETE, 3, BARRIER)
        self.rect(x+14, y, 6, 7, STEELBLUE, 7)
        self.rect(x+17, y-7, 3, 7, CONCRETE, 3, BARRIER)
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
            # Replace the sheer district walls between the roads.
            self.rect(left, 479, right-left, 51, GRASS)
            for center in (468, 540):
                self.rect(left, center-12, right-left, 24, GRASS)
                self.rect(left-6, center-8, right-left+12, 16, ROAD if center == 540 else DIRT)
                if center == 540:
                    for x in range(left, right, 12):
                        self.rect(x, center, 6, 1, YELLOW)
                for x in (left+10, right-10):
                    self.model(x, center-10, 170)
                    self.model(x, center+10, 170)
                north = center == 468
                outer = center-12 if north else center+12
                self.rect(left, outer, right-left, 1, GRASS, 6, ROCK)
            # Two L-shaped banks leave staggered, level paths into the hollow.
            self.rect(left+14, 476, 12, 10, DIRT)
            self.rect(right-26, 523, 12, 9, DIRT)
            banks = [(left, 479, 14, 51), (right-14, 479, 14, 51),
                     (left+26, 479, right-left-26, 7), (left, 523, right-left-26, 7)]
            # Build one level at a time so the corners meet. Walkers can
            # step up one unit and close to melee range on each wide tread.
            for height, inset in ((1, 0), (2, 3), (3, 6)):
                for x, y, w, h in banks:
                    if min(w, h) > 2*inset:
                        self.rect(x+inset, y+inset, w-2*inset, h-2*inset, GRASS, height, ROCK)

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
        # Green belts separate building plots without boxing in the spawns.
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

        # Lay the district surfaces before cutting roads and placing buildings.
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
        self.roads()
        self.road_furniture()

    def roads(self):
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

    def road_furniture(self):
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
        for x, y, model in [(85, 128, 7), (234, 114, 7), (914, 192, 117), (958, 242, 117),
                            (134, 792, 153), (952, 814, 153), (478, 204, 7), (610, 798, 7)]:
            self.model(x, y, model)
        for x in (68, 226, 802, 944):
            for y in (254, 414, 586, 756):
                self.model(x, y, 117)
                self.model(x+6, y+5, 170)
        for x in (280, 738):
            for y in (294, 730):
                self.model(x, y, 7)
                self.light(x, y, 12, 22, (91, 88, 67))
        for x in (208, 816):
            for y in (366, 662):
                self.rect(x-8, y-6, 16, 12, CANVAS if x < 512 else STEELBLUE, 8)
        for x, y in [(842, 794), (858, 794), (830, 904), (170, 904), (86, 830)]:
            self.rect(x, y, 16, 8, FREIGHT if x > 512 else CRATE, 5)

    def building(self, cx, y, width, depth, material, use, name=None, *, clearance=9):
        """One open interval per cell. Keep a clear central aisle between opposite doors."""
        x, end = cx-width//2, y+depth
        large = use in ('barn', 'workshop', 'depot', 'gym')
        high = 16 if large else max(self.door_height,clearance)+2
        door = 8 if large else 5
        floor = PLANK if use in ('house', 'lodge', 'school') else TILE if use in ('clinic', 'shop') else CONCRETE
        trim = WHITE if material in (SIDING, BARN, BRICK) else TIN
        self.buildings.append((x, y, width, depth, use))
        self.rect(x-1, y-1, width+2, depth+2, CONCRETE, ceiling=high+5, upper=SKY)
        # Native solid cells stop the engine's visibility rays at the walls.
        # The lower sky around the shell limits their visible height.
        solid = bytes((0, material, 0))
        for j in range(y, end):
            self.cells[j][x:x+width] = [solid]*width
        self.rect(x+2, y+2, width-4, depth-4, floor, 0, material, high, TRIM, trim)
        for side in (x, x+width-2):
            for j in range(y+5, end-7, 12):
                self.rect(side, j, 2, 6, trim, 4, material, 9, TRIM, material)
        for face in (y, end-2):
            self.rect(cx-door, face, 2*door, 2, floor, 0, trim, high-2, TRIM, trim)
            for side in (x+3, x+width-9):
                self.rect(side, face, 6, 2, trim, 4, material, 9, TRIM, material)
            for side in (x, x+width-2):
                self.rect(side, face, 2, 2, trim, high+3, trim)
        # A covered loading apron or front porch, with freestanding columns.
        canopy = AWNING if use == 'shop' else SHINGLE if use in ('house', 'lodge') else trim
        self.rect(cx-door-5, end, 2*door+10, 7, CONCRETE, ceiling=high, upper=SKY)
        self.rect(cx-door-4, end, 2*door+8, 6, CONCRETE, ceiling=high-2, roof=canopy, upper=canopy)
        for side in (cx-door-4, cx+door+2):
            self.rect(side, end+4, 2, 2, canopy, high-2, trim, high, SKY, canopy)
        if name:
            # Top and bottom of the hanging sign align with the repeating texture.
            left = round((cx-8)/16)*16
            self.rect(left-1, end+6, 18, 3, CONCRETE, ceiling=16, upper=SKY)
            self.rect(left, end+7, 16, 1, CONCRETE, ceiling=self.door_height, roof=BLACK, upper=SHOP+SHOPS.index(name))
        else:
            self.rect(x+3, y+1, 4, 4, BLACK, high+7, BRICK)
            for side in (cx-door-7, cx+door+7):
                self.model(side, end+3, 23)
        self.light(cx, y+depth//2, high-3, min(31, width//2+6),
                   (145, 175, 184) if use == 'clinic' else (184, 151, 107))

        def fixture(i, j, w, h, height, wall, top=None):
            self.rect(i, j, w, h, top or wall, height, wall, high, TRIM, trim)

        left, right = x+4, x+width-10
        middle = y+depth//2
        if use in ('house', 'lodge'):
            # A partition screens the sleeping area from the front sitting room.
            fixture(x+2, middle, width//2-8, 2, high-1, material)
            fixture(left, y+5, 5, 9, 2, PLANK, WHITE)
            fixture(right, middle+3, 6, 3, 3, PLANK)
            self.model(right+2, middle+4, 86, up=0, radius=1)
            self.model(left+3, end-6, 9, 180, radius=3)
        elif use == 'school':
            for row in range(y+10, end-6, 10):
                for side in (left, right):
                    self.model(side+3, row, 71, radius=3)
                    self.model(side+3, row+3, 27, radius=1)
            fixture(left, y+2, 12, 1, 8, OLIVE)
            for i in range(3):
                self.model(right+i*2, y+4, 30, radius=1)
        elif use == 'clinic':
            for row in range(y+5, end-9, 14):
                for side in (left, right):
                    fixture(side, row, 6, 9, 3, STEELBLUE, WHITE)
                    fixture(side, row, 6, 2, 4, WHITE)
                    fixture(side-1, row+10, 8, 1, 7, MEDICAL)
        elif use == 'shop':
            for row in range(y+6, end-6, 11):
                for side in (left, right):
                    fixture(side, row, 7, 3, 4, CRATE, PLANK)
                    self.model(side+2, row+1, 131, radius=1)
                    self.model(side+5, row+1, 69)
        elif use == 'gym':
            for side in (left, right):
                for step in range(3):
                    fixture(side+step*2, y+5, 2, depth-10, 2+step, PLANK)
        else:
            for j in range(y+6, end-7, 12):
                if use == 'workshop':
                    self.model(left+3, j, 87, radius=3)
                    self.model(right+3, j, 83, radius=2)
                    self.model(right+2, j+3, 88, radius=1)
                else:
                    fixture(left, j, 6, 6, 6, HAY if use == 'barn' else CRATE)
                    self.model(right+3, j, 37, radius=3)
                    self.model(right+3, j, 34, radius=1)

    def tree(self, x, y, kind=118):
        self.model(x, y, kind, (x*13+y*7)%360)
        self.trees.append((x, y))

    def neighborhoods(self):
        # Cedar Heights. A broken garden wall and side alleys join two streets.
        self.rect(96, 249, 16, 15, DIRT)
        self.rect(112, 254, 20, 10, DIRT)
        self.rect(908, 748, 24, 18, DIRT)
        self.rect(886, 750, 28, 10, DIRT)
        self.rect(76, 130, 60, 9, ROAD)
        self.rect(74, 194, 59, 10, ROAD)
        for i, (x, y) in enumerate([(104, 90), (158, 82), (212, 92), (104, 152),
                                    (104, 216), (176, 256), (254, 84)]):
            self.building(x, y, 36, 32, (SIDING, BRICK, PLANK)[i%3], 'house')
            for side in (-1, 1):
                self.rect(x+side*21-1, y+5, 2, 22, TRIM, 3, BRICK)
                self.model(x+side*14, y+35, 170)
        for x, y in [(78, 94), (130, 96), (185, 83), (132, 208), (166, 238), (204, 280)]:
            self.tree(x, y, 117)
        self.truck(79, 165)

        # Orchard packing sheds, market garden, and parallel rows of fruit trees.
        self.building(824, 88, 50, 36, PLANK, 'depot', 'FRUIT')
        self.building(920, 82, 36, 38, SIDING, 'house')
        self.building(926, 206, 44, 40, BARN, 'barn')
        for x in range(800, 969, 18):
            for y in range(90, 286, 20):
                cell = self.cells[y][x]
                if cell[0] and cell[4] in (MOSS, GRASS) and cell[1] == 0 and cell[2] == 32:
                    self.tree(x, y, 117)
                    if y%40 == 10:
                        self.model(x+3, y+2, 23)
        for x, y in [(909, 166), (906, 260), (790, 182), (812, 270)]:
            self.rect(x, y, 9, 5, CRATE, 4)
            self.model(x+4, y+2, 131, radius=1)
        # Dairy. Silos have stepped steel caps and an open gap between them.
        self.building(104, 760, 48, 56, BARN, 'barn', 'DAIRY')
        self.building(206, 898, 36, 36, SIDING, 'house')
        self.building(104, 890, 42, 44, PLANK, 'barn')
        for cx in (77, 105):
            for inset in range(5):
                length = 18-inset*2
                for w, h in [(length, length-6), (length-6, length)]:
                    self.rect(cx-w//2, 733-h//2, w, h, TIN, 21+inset, TIN if not inset else STEELBLUE)
        for x in (66, 128):
            for y in (842, 865):
                self.rect(x, y, 2, 15, PLANK, 4)
        for x, y in [(96, 855), (166, 770), (160, 800), (237, 919), (245, 896)]:
            self.rect(x, y, 12, 7, HAY, 5)
        # Motor Works. A repair bay, parts store and a dispatch office around the lot.
        self.building(920, 766, 48, 60, STEELBLUE, 'workshop', 'GARAGE')
        self.building(806, 892, 40, 38, BRICK, 'depot')
        self.building(926, 888, 36, 36, BLOCK, 'house')
        for x in (905, 923, 941):
            self.truck(x, 850)
            self.model(x+4, 873, 83, radius=2)
        for x in (790, 816):
            self.rect(x, 946, 20, 8, FREIGHT, 8)
        self.rect(786, 928, 2, 20, STRIPE, 5)

    def town(self):
        # North campus. Side streets connect the back doors without crossing the highway.
        for x in (336, 532):
            self.rect(x, 162, 156, 10, ROAD)
            self.rect(x, 268, 156, 12, ROAD)
            self.rect(x, 724, 156, 12, ROAD)
            self.rect(x, 838, 156, 10, ROAD)
        self.building(440, 184, 60, 62, BRICK, 'school', 'SCHOOL')
        self.building(368, 186, 48, 58, BLOCK, 'gym')
        self.building(578, 190, 58, 56, WHITE, 'clinic', 'CLINIC')
        self.building(650, 198, 44, 42, MEDICAL, 'depot')
        for x in (538, 616):
            self.rect(x-4, 252, 8, 2, WHITE, 8, MEDICAL)
            self.light(x, 255, 8, 18, (183, 88, 75))
        for x in (348, 380, 408):
            self.model(x, 258, 9, radius=3)
        # Abandoned school bus and triage lane. Crosswalks are clear for the whole squad.
        self.rect(390, 286, 34, 10, YELLOW, 8, COACH)
        self.model(426, 292, 84, radius=1)
        self.model(430, 294, 131, radius=1)
        for x in (394, 416):
            self.rect(x, 295, 4, 2, BLACK, 3)
        self.truck(608, 282)
        self.barrier(548, 296, 14)
        for x in (558, 596):
            self.model(x, 259, 168, radius=1)
            self.rect(x-3, 279, 6, 10, WHITE, 3, MEDICAL)
            self.model(x, 280, 131, radius=1)
        for y in (291, 739):
            for x in range(498, 527, 4):
                self.rect(x, y, 2, 9, WHITE)
        # South square. Open stalls face a grocery, warehouse and a pair of shops.
        self.building(452, 752, 56, 52, BRICK, 'shop', 'MARKET')
        self.building(368, 770, 46, 44, STEELBLUE, 'depot')
        self.building(578, 754, 46, 40, SIDING, 'shop')
        self.building(650, 750, 48, 46, PLANK, 'shop')
        for x in (400, 488, 556, 598, 632, 676):
            for y in (808, 826):
                self.rect(x-9, y-6, 18, 12, CONCRETE, ceiling=11, upper=SKY)
                self.rect(x-8, y-5, 16, 10, CONCRETE, ceiling=9, roof=AWNING, upper=AWNING)
                for dx in (-8, 7):
                    self.rect(x+dx, y-5, 1, 10, PLANK, 9, PLANK)
                self.rect(x-6, y, 12, 3, PLANK, 3, CRATE, 9, AWNING)
                self.model(x+3, y+1, 69)
                self.model(x-4, y+1, 131, radius=1)
        self.houses()
        for x in (252, 346, 486, 538, 678, 772):
            for y in (300, 716):
                self.model(x, y, 143)
                self.light(x, y, 9, 18, (132, 114, 84))

    def houses(self):
        # Short blocks flank the ridges. Courtyards allow rotations between exit lanes.
        for x in (356, 470, 554, 668):
            for y in (350, 628):
                self.building(x, y, 34, 34, BRICK if x in (470, 554) else SIDING, 'house')

    def bypasses(self):
        # A woodland ranger station and a logging camp flank the western trail.
        self.building(206, 394, 36, 40, PLANK, 'lodge', 'RANGER')
        self.building(212, 574, 40, 44, PLANK, 'barn')
        for x, y in [(130, 420), (200, 528), (138, 580), (230, 456)]:
            for j in range(3):
                self.rect(x, y+j*3, 14, 2, PLANK, 3+j%2)
                self.model(x-3, y+j*3, 130, radius=1)
        # Freight access and a bonded yard. Staggered containers leave two lanes.
        self.building(812, 390, 44, 44, TIN, 'depot', 'DEPOT')
        self.building(812, 582, 44, 44, BRICK, 'workshop')
        for i, y in enumerate((452, 480, 530, 558, 600)):
            for x in (862, 900):
                self.rect(x, y, 26, 10, TIN, 8 if i%2 else 13, FREIGHT if (i+x//4)%2 else STEELBLUE)
            self.model(858, y, 34, radius=1)
        for x, y in [(826, 456), (792, 526), (868, 494), (872, 628)]:
            self.truck(x, y)

    def woodland(self):
        # Use stable clusters and clear the roads, walls, camera starts and door aprons.
        from random import Random
        rng = Random(793)
        occupied = set()
        for x, y in self.trees:
            occupied.add((x//10, y//10))
        for cx, cy, rx, ry, count in [
            (512, 61, 473, 33, 172), (512, 966, 473, 32, 174),
            (64, 505, 37, 410, 136), (964, 507, 33, 404, 108),
            (138, 495, 101, 208, 178), (904, 472, 58, 193, 42),
            (278, 220, 63, 82, 48), (754, 216, 62, 76, 43),
            (272, 810, 64, 82, 52), (744, 812, 62, 76, 45),
            (352, 105, 94, 48, 42), (660, 109, 104, 53, 50),
            (356, 910, 96, 44, 53), (668, 910, 96, 44, 50),
            (410, 380, 187, 38, 69), (614, 376, 172, 43, 56),
            (410, 636, 180, 40, 65), (614, 646, 178, 46, 60),
        ]:
            for _ in range(count):
                x, y = rng.randint(cx-rx, cx+rx), rng.randint(cy-ry, cy+ry)
                key = x//10, y//10
                if abs(x-206) < 12 and 434 <= y <= 480:
                    continue
                if key in occupied or (244 < x < 786 and 422 < y < 604):
                    continue
                if any(not self.cells[j][i][0] or self.cells[j][i][4] not in (GRASS, MOSS) or self.cells[j][i][2] != 32
                       for i in (x-3, x, x+3) for j in (y-3, y, y+3)):
                    continue
                occupied.add(key)
                self.tree(x, y, rng.choice((117, 118, 118, 118)))
                if rng.randrange(3) == 0:
                    self.model(x+2, y+3, 170, rng.randrange(360))

    def roadside(self):
        # A stalled convoy and chicanes break long views but keep lane centers open.
        for x, y in [(285, 294), (730, 332), (262, 718), (756, 678),
                     (482, 398), (536, 608), (332, 582), (682, 386)]:
            self.truck(x, y)
        for y in (200, 360, 656, 830):
            for x in (486, 520):
                self.barrier(x, y+(14 if x == 522 else 0), 15)
        for x in (276, 396, 584, 732):
            for y in (308, 710):
                self.rect(x, y, 13, 6, CRATE, 4)
                self.model(x+5, y+2, 34, radius=1)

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
        self.loading_bay(x, y)
        # Use the truck's cargo box and a pallet stack for hard cover.
        # Leave the middle lane and both shoulders open for a retreat.
        self.truck(x-20, y-20)
        self.rect(x+18, y-15, 6, 6, CRATE, 6)
        self.rect(x+12, y-9, 12, 3, CONCRETE, 3, BARRIER)
        self.light(x, y, 6, 16, (82, 139, 116))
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
        self.neighborhoods()
        self.town()
        self.bypasses()
        self.roadside()
        self.woodland()
        # Two outer Rogue starts are beyond reach of the original interiors.
        # Keep their pads and roads clear and give each a small supply cabin.
        for x, y, material in [(544, 864, PLANK), (880, 572, STEELBLUE)]:
            self.cabin(x, y, material)
            self.buildings.append((x, y, 24, 24, 'cabin'))
        for group, (_, _, yaw) in zip(STARTS, SQUADS):
            for sx, sy, _ in group:
                self.entity(sx, sy, 5, 2, yaw*10, 100)

        # Alternatives have distinct map IDs. Only the chosen ID is spawned,
        # so both clients use the normal shared item list, even on respawn.
        for _, item, (x, y) in candidates():
            kind, tag = SHOTGUN if item == SHOTGUN else (item, 0)
            self.entity(x, y, 1, kind, 0, a=tag)

        # Keep this block last. The Solo server reserves these item IDs
        # until Command opens a cache. Normal map pickups are independent.
        for (x, y, _), offsets in zip(HUBS + EXITS, CACHE_OFFSETS, strict=True):
            for (dx, dy), kind in zip(offsets, CACHE_LOAD, strict=True):
                self.entity(x+dx, y+dy, 1, kind, 0)

    def overview(self):
        """Sample the built terrain so the map stays aligned with player coordinates."""
        # The menu and standalone overview retain the complete legend. In a
        # match the HUD supplies live exit markers, and the radar needs roads
        # and buildings without the large district labels on top of them.
        parts = ['<svg xmlns="http://www.w3.org/2000/svg" id="radar" viewBox="0 0 1024 1024">',
                 '<title>Blackwood • North up • 1,024 units</title>',
                 '<style>#radar:target #tactical, #tactical:target .overview {display:none}</style>',
                 '<rect width="1024" height="1024" fill="#11252a"/>']
        palette = {ROAD: '#737f83', WHITE: '#c6c9b6', YELLOW: '#efba5c',
                   GRASS: '#294b40', MOSS: '#1f4034', DIRT: '#827055',
                   CONCRETE: '#536362', STUBBLE: '#726a42', CRATE: '#bd935c'}
        paths = {}
        for y in range(16, 1008, 2):
            start, last = 16, None
            for x in range(16, 1010, 2):
                cell = self.cells[y][x]
                color = palette.get(cell[4], '#b0b8a9') if cell[0] else None
                if cell[0] and cell[1] and cell[4] == MOSS:
                    color = ['#395547', '#466253', '#536e59', '#62775f'][min(3, cell[1]//4)]
                if color != last:
                    if last:
                        paths.setdefault(last, []).append(f'M{start} {y+1}H{x}')
                    last, start = color, x
        for color, lines in paths.items():
            parts.append(f'<path stroke="{color}" stroke-width="2.1" d="{"".join(lines)}"/>')
        for x, y in self.trees:
            parts.append(f'<circle cx="{x}" cy="{y}" r="5" fill="#19392f" stroke="#49725a"/>')
        for x, y, w, h, use in self.buildings:
            industrial = ('depot','barn','workshop','dispatch','freight','boxcar','garage','hangar','sawmill')
            fill = '#d49063' if use in industrial else '#d5d1b2'
            if use in ('milking','hayloft','packing','farmhouse','coldstore'):
                fill = '#b9bf88'
            elif use in ('clinic','hospital','triage','gym','school'):
                fill = '#99c1c0'
            outline = self.outlines.get((x,y,w,h,use))
            if outline:
                polygon, doors = outline
                points = ' '.join(f'{i},{j}' for i,j in polygon)
                parts.append(f'<polygon points="{points}" fill="{fill}" stroke="#162c30" stroke-width="2"/>')
                for (i,j),(u,v) in doors:
                    parts.append(f'<path d="M{i} {j}L{u} {v}" stroke="#384d4d" stroke-width="3"/>')
                continue
            parts.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{fill}" '
                         f'stroke="#162c30" stroke-width="2"/><path stroke="#384d4d" stroke-width="3" '
                         f'd="M{x+w//2} {y}v6m0 {h-12}v6"/>')
        parts.append('<g fill="none" stroke="#d8f6dc" stroke-opacity=".13">')
        for k in range(64, SIZE, 64):
            parts.append(f'<path d="M{k} 16V1008M16 {k}H1008"/>')
        parts.append('</g><g id="tactical" font-family="system-ui,sans-serif" text-anchor="middle" font-weight="bold">')

        def label(x, y, text, color='#f3f4db'):
            w = len(text)*13+24
            parts.append(f'<rect x="{x-w/2}" y="{y-22}" width="{w}" height="34" rx="5" fill="#0d1c20" opacity=".92"/>'
                         f'<text x="{x}" y="{y+3}" fill="{color}" font-size="21">{text}</text>')

        parts.append('<g class="overview">')
        starts = [group[0] for group in getattr(self,'squads',STARTS)]
        for x, y, _ in starts:
            parts.append(f'<path d="M{x} {y-12}l12 12 -12 12 -12 -12Z" fill="#8fdafa" stroke="#142a34" stroke-width="3"/>')
        for (x, y, _), name in zip(EXITS, ('A · Gate', 'B · Helipad', 'C · Rail yard')):
            parts.append(f'<circle cx="{x}" cy="{y}" r="12" fill="#c8fb76" stroke="#183f2b" stroke-width="4"/>')
            label(x, y+53, name, '#c8fb76')
        parts.append('</g>')
        for (x, y, _), name in zip(starts, DISTRICTS):
            label(x, y-38 if y < 512 else y+50, name, '#8fdafa')
        for x, y, text in [(512, 154, 'School + clinic'), (512, 872, 'Market square'),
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
        struct.pack_into('<i4B4i', header, 916, -10000, 40, 80, 100, 255, 4, 0x777d81, 0, 0)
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

    def street_grid(self):
        # Keep a two-unit clearance envelope along the entire edge, including
        # doorways. Flood from extraction so patrol goals cannot be isolated.
        # A byte mask keeps clearance checks cheap across the full grid.
        clear = [bytearray(cell[0] != 0 and cell[1] == 0 and cell[2]>=self.route_height
                           for cell in row) for row in self.cells]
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
        return points, graph, safe

    def routes(self):
        points, graph, safe = self.street_grid()
        ids = {point: i for i, point in enumerate(points)}
        step = 6
        for x, y, w, h, use in self.buildings:
            cx = x+w//2
            if not all(safe(cx, j) for j in range(y-2, y+h+10)):
                raise ValueError(f'Blocked {use} aisle at {cx}, {y}')
        for x, y, _ in ROGUE_STARTS:
            if (x, y) not in ids or len(graph[ids[x, y]]) != 4:
                raise ValueError(f'Obstructed Rogue start at {(x, y)}')
        for anchor in EXITS:
            if anchor[:2] not in ids:
                raise ValueError(f'Exit off the navigation graph at {anchor}')
        pickups = {e[:3] for e in map(ENTITY.unpack, self.entities) if PISTOL <= e[4] <= SNIPER}
        for x, y, _ in [*EXITS, *HUBS, *TERMINALS, *WALKS, *pickups, *(p for group in STARTS for p in group)]:
            if not safe(x, y) or min((x-i)**2+(y-j)**2 for i, j in points) > step**2:
                raise ValueError(f'Unreachable checkpoint anchor at {x}, {y}')
        return [(x, y, 2) for x, y in points], graph


def write_materials(folder):
    (folder.parent / 'textures/outbreak').mkdir(parents=True, exist_ok=True)
    markings(folder.parent / 'textures/outbreak')
    settings = ['mapsoundreset', 'texturereset', 'loadsky "steini/steini4"',
                'fog 156', 'fogcolour 0xb4bec0']
    settings.extend(f'texture 0 "{name}"' for name in TEXTURES)
    (folder / 'blackwood_checkpoint.cfg').write_text('\n'.join(settings) + '\n')
