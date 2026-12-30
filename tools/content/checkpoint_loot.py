"""Blackwood's ordinary indoor pickups. Each roll produces one shared map item."""
from dataclasses import dataclass

# The shotgun shares the rifle map entity and uses weapon ID 3 in attr2.
PISTOL, RIFLE, GRENADE, HEALTH, HELMET, ARMOUR, SNIPER = range(3, 10)
SHOTGUN = (RIFLE, 3)
ITEMS = (PISTOL, RIFLE, SHOTGUN, SNIPER, GRENADE, HEALTH, HELMET, ARMOUR)


@dataclass(frozen=True)
class Area:
    name: str
    odds: tuple  # percentages in ITEMS order for each mixed pickup
    guns: tuple  # guaranteed guns, each with two equally likely positions
    mixed: tuple

    def rolls(self):
        if len(self.odds) != len(ITEMS) or min(self.odds) < 0 or sum(self.odds) != 100:
            raise ValueError(f'Invalid loot percentages for {self.name}')
        for kind, a, b in self.guns:
            yield [(50, kind, a), (100, kind, b)]
        for pos in self.mixed:
            choices = []
            total = 0
            for kind, weight in zip(ITEMS, self.odds):
                if weight:
                    total += weight
                    choices.append((total, kind, pos))
            yield choices


#                              Pistol  AR  SG  Sniper  Grenade  Health  Helmet  Vest
AREAS = (
    Area('Cedar Heights',      (10,  0,  3,  0, 17, 45, 20,  5), (
        (PISTOL, (104, 158), (104, 164)), (PISTOL, (158, 108), (158, 102)),
        (PISTOL, (104, 116), (104, 110)), (PISTOL, (212, 116), (212, 110))),
        ((104, 232), (176, 272), (254, 100))),
    Area('North Orchard',      ( 6,  2,  7,  0, 20, 40, 20,  5), (
        (PISTOL, (824, 118), (824, 112)), (PISTOL, (824,  94), (824, 100)),
        (PISTOL, (920, 114), (920, 108)), (PISTOL, (926, 212), (926, 218))),
        ((814, 106), (920, 92), (926, 238))),
    Area('Blackwood Dairy',    ( 4,  0, 12,  0, 19, 40, 20,  5), (
        (PISTOL, (104, 810), (104, 804)), (PISTOL, (104, 896), (104, 902)),
        (PISTOL, (206, 904), (206, 910)), (PISTOL, (104, 928), (104, 922))),
        ((104, 778), (206, 926), (112, 912))),
    Area('Motor Works',        ( 4,  5,  5,  0, 21, 35, 20, 10), (
        (PISTOL, (920, 820), (920, 814)), (PISTOL, (806, 898), (806, 904)),
        (PISTOL, (926, 894), (926, 900)), (PISTOL, (806, 924), (806, 918))),
        ((920, 788), (926, 916), (920, 798))),

    Area('School and clinic',  ( 4, 10,  5,  6, 10, 50, 10,  5), (
        (RIFLE, (368, 194), (368, 210)), (PISTOL, (578, 198), (578, 212)),
        (RIFLE, (440, 238), (440, 222)), (PISTOL, (650, 206), (650, 218))),
        ((368, 232), (440, 196), (452, 210), (578, 234), (566, 206),
         (590, 224), (650, 232), (358, 218))),
    Area('Market Square',      ( 5, 12, 10,  5, 18, 30, 12,  8), (
        (RIFLE, (452, 796), (452, 780)), (PISTOL, (368, 778), (368, 786)),
        (PISTOL, (368, 806), (368, 800)),
        (RIFLE, (650, 758), (650, 768)), (PISTOL, (578, 762), (578, 776)),
        (PISTOL, (556, 880), (556, 874))),
        ((452, 760), (440, 778), (578, 788), (650, 788),
         (658, 780), (464, 770))),
    Area('Pine Trail',         ( 2, 10, 12, 15, 16, 25, 12,  8), (
        (RIFLE, (206, 402), (206, 414)), (RIFLE, (212, 610), (212, 598))),
        ((206, 426), (215, 404), (198, 420), (212, 582),
         (204, 592), (220, 592), (204, 604), (220, 604))),
    Area('Freight Road',       ( 2, 18, 10,  8, 20, 20, 12, 10), (
        (RIFLE, (812, 398), (812, 410)), (RIFLE, (812, 618), (812, 604)),
        (PISTOL, (892, 580), (892, 588)), (PISTOL, (820, 420), (820, 416))),
        ((812, 426), (804, 404), (812, 590),
         (804, 598), (820, 610), (803, 616))),

    Area('North houses',       ( 5,  8,  5,  2, 15, 45, 15,  5),
         tuple((kind, (x, 358), (x, 366)) for x, kind in
               zip((356, 470, 554, 668), (RIFLE, PISTOL, RIFLE, PISTOL))),
         tuple((x, 377) for x in (356, 470, 554, 668))),
    Area('South houses',       ( 7,  5,  8,  0, 15, 45, 15,  5),
         tuple((kind, (x, 636), (x, 644)) for x, kind in
               zip((356, 470, 554, 668), (PISTOL, RIFLE, RIFLE, PISTOL))),
         tuple((x, 655) for x in (356, 470, 554, 668))),
    Area('Highway Gate',       ( 0, 20,  5,  5, 25, 25, 10, 10),
         tuple((RIFLE, (x, 486), (x, 490)) for x in (474, 550)),
         ((468, 498), (480, 498), (544, 498), (556, 498))),
    Area('Helipad',            ( 0, 15,  5,  5, 15, 35, 10, 15),
         tuple((RIFLE, (x, 474), (x, 478)) for x in (284, 356)),
         ((278, 486), (290, 486), (350, 486), (362, 486))),
    Area('Rail Yard',          ( 0, 20, 10,  5, 30, 15, 10, 10), (
        (RIFLE, (688, 464), (688, 450)), (RIFLE, (754, 450), (754, 454))),
        ((720, 450), (720, 464), (748, 462), (760, 462))),
)


def candidates():
    # The map and generated header consume these entries in exactly the same
    # order. A limit of 100 ends one roll, immediately before the next one.
    for area in AREAS:
        for roll in area.rolls():
            yield from roll
