"""Extract the passable ground around Highway Gate from the actual Blackwood generator."""
import json
from pathlib import Path
import sys

from tools.content.checkpoint import EXITS, Site, WALKS


def arena():
    site = Site()
    site.build()
    x, y, _ = EXITS[0]
    start = WALKS[0][:2]
    left, top = x - 32, y - 14
    # The online encounter stays on the level highway. Leave room for a
    # survivor's collision radius, including at vehicle and fence boundaries.
    def ground(i, j):
        cell = site.cells[j][i]
        return cell[0] != 0 and cell[1] == 0 and (i, j) not in site.blocked

    rows = [''.join('.' if ground(i, j) else '#' for i in range(left, x+32))
            for j in range(top, start[1]+14)]
    return dict(left=left, top=top, rows=rows, exit=[x, y], start=start)


if __name__ == '__main__':
    Path(sys.argv[1]).write_text(json.dumps(arena()))
