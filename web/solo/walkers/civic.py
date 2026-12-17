"""Map the shared Walker mesh onto the 1254-square clinic and residential skins."""

# Distances from the body axis at each arm ring, in atlas pixels.
# Each row gives the original center, the two new centers and the width scale.
# The small thumb rings share their own UV island alongside the palm.
_ARM = {
    # y    source  nurse civilian width
    234: (103,  98, 103, .90),
    257: (118, 110, 118, .80),
    295: (136, 128, 133, .78),
    351: (152, 151, 152, .76),
    389: (172, 151, 168, .72),
    419: (189, 174, 180, .62),
    441: (194, 188, 190, .74),
    460: (205, 196, 201, .85),
    494: (221, 215, 219, .80),
    543: (244, 246, 246, .77),
    574: (257, 261, 260, .80),
    582: (258, 262, 261, .78),
    603: (257, 260, 260, .74),
    631: (267, 272, 271, .76),
    663: (270, 274, 275, .70),
    686: (259, 263, 267, .72),
    690: (251, 258, 259, .80),
    604: (249, 246, 246, .80),
    632: (239, 236, 237, .42),
    657: (231, 232, 232, .40),
}


def uv(name, part, side, rear, u, v):
    """Return normalized texture coordinates with the seam inside the silhouette."""
    axis = 937 if rear else 318
    direction = -side if rear else side
    if part == 'arm':
        source, nurse, civilian, scale = _ARM[v]
        center = nurse if name == 'nurse' else civilian
        u = axis + direction*center + (u - axis - direction*source)*scale
        if rear and side == -1 and v >= 604:
            u += 2
        if not rear and v in (632, 657):
            u -= 1
    elif part == 'torso':
        if v == 199:
            u = axis + (u-axis)*.80
        # Finish above the split between the trouser legs.
        v = min(v, 666)
    elif part == 'leg' and v >= 805:
        center = axis + direction*{805: 89, 855: 96, 902: 100, 960: 106, 1018: 112,
                                   1069: 118, 1109: 121, 1128: 124}[v]
        u = center + (u-center)*.80
    return u/1254, v/1254
