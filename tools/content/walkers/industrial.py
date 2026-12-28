"""UV fit for the Mechanic, Soldier and Railway Worker on the Farmhand rig."""

# The three atlases share a silhouette. Insets keep interpolated UVs on the
# opaque fabric and fingers between the mesh rings, including the thumb island.
# Keyed by atlas row, values are template offset, fitted offset and width scale.
_ARM = {
    257: (118, 115, .83), 295: (136, 133, .79), 351: (152, 152, .83),
    389: (172, 168, .82), 419: (189, 184, .80), 441: (194, 193, .82),
    460: (205, 203, .82), 494: (221, 220, .80), 543: (244, 246, .77),
    574: (257, 260, .72), 582: (258, 262, .73), 603: (257, 261, .73),
    631: (267, 274, .67), 663: (270, 276, .60), 686: (259, 268, .67),
    690: (251, 264, .70),
    604: (249, 246, .75), 632: (239, 236, .36), 657: (231, 234, .40),
}


def uv(name, part, side, rear, u, v):
    """Return normalized texture coordinates on the 1,254-pixel skins."""
    axis = 937 if rear else 318
    direction = -side if rear else side
    if part == 'arm' and v in _ARM:
        source, fitted, width = _ARM[v]
        u = axis + direction*fitted + (u-axis-direction*source)*width
        if name == "railway" and side == 1 and not rear and v in (632, 657):
            u -= 2
        if v == 657:
            v = 640
    elif part == 'head':
        center = 937 if rear else 315
        u = center + (u-center)*.96
    elif part == 'leg' and v >= 902:
        center = axis + direction*{902: 100, 960: 106, 1018: 112, 1069: 118,
                                  1109: 121, 1128: 124}[v]
        u = center + (u-center)*.84
    elif part == 'boot':
        center = axis + direction*{1104: 119, 1143: 119, 1179: 126, 1206: 132, 1224: 133}[v]
        u = center + (u-center)*.87
    return u/1254, v/1254
