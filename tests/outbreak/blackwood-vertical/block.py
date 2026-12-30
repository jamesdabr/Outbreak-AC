"""Generate the clinic test block, including every walkable layer in each column."""
from functools import lru_cache
from tools.content import checkpoint
from tools.content.pack import write_routes

X, Y = 512, 504
STEP = 6


def geometry(span):
    # Bounds are relative to the middle of the road. Each slab is one unit thick.
    garage = span-24
    decks = [
        (garage, -18, garage+24, 18, 12, 'Garage'),
        (-24, -6, garage, 6, 12, 'Bridge'),
        (-48, -18, -24, 18, 12, 'Clinic'),
        (-60, -30, -24, -18, 12, 'Landing'),
        (-60, 6, -48, 18, 24, 'Landing'),
        (-48, -18, -24, 18, 24, 'Roof'),
    ]
    for i in range(12):
        decks.append((garage+6, 40-2*i, garage+18, 42-2*i, i+1, 'Garage stairs'))
        decks.append((-60, -18+2*i, -48, -16+2*i, 13+i, 'Clinic stairs'))
    return decks


def routes(decks, inset):
    # Sweep the largest infected footprint. Restrict edges to fully supported
    # lanes. A slab above the head leaves the street below available.
    radius, height = 1.7, 9.5

    @lru_cache(None)
    def floors(x, y):
        near = [(a,b,c,d,z) for a,b,c,d,z,_ in decks
                if a-radius < x < c+radius and b-radius < y < d+radius]
        levels = []
        for z in sorted({0, *(p[4] for p in near)}):
            if any(z < top < z+height+1 for *_,top in near):
                continue
            if z > 2 and not all(any(a <= u <= c and b <= v <= d and z-2 <= top <= z
                                 for a,b,c,d,top in near)
                             for u in (x-radius,x+radius) for v in (y-radius,y+radius)):
                continue
            levels.append(z)
        return levels

    # Half-cell inset gives a twelve-unit staircase or bridge two lanes.
    xs, ys = range(-60+inset,61,STEP), range(-54+inset,55,STEP)
    ids = {(x,y,z): i for i,(x,y,z) in enumerate(
        (x,y,z) for x in xs for y in ys for z in floors(x,y))}
    edges = [[] for _ in ids]
    for (x,y,z),i in ids.items():
        for dx,dy in ((1,0),(0,1)):
            level = z
            for step in range(1,STEP+1):
                heights = floors(x+dx*step, y+dy*step)
                level = next((h for h in heights if abs(h-level) <= 1), None)
                if level is None:
                    break
            else:
                j = ids.get((x+dx*STEP,y+dy*STEP,level))
                if j is None:
                    continue
                edges[i].append(j)
                edges[j].append(i)
    reached = {ids[inset,inset,0]}
    todo = list(reached)
    for i in todo:
        for j in edges[i]:
            if j not in reached:
                reached.add(j)
                todo.append(j)
    if len(reached) != len(ids):
        raise ValueError(f'Disconnected nodes: {[p for p,i in ids.items() if i not in reached]}')
    return [(x,y,z+2) for x,y,z in ids], edges


def bake(folder, span=48, turns=0, inset=STEP//2):
    def rotate(x, y):
        for _ in range(turns):
            x, y = -y, x
        return x, y

    decks = geometry(span)
    points, edges = routes(decks, inset)
    site = checkpoint.Site()
    site.build()
    # All test actors stay in this isolated patch. Preserve roster and item IDs.
    site.rect(X-70,Y-66,140,132,checkpoint.ROAD,ceiling=40)
    for i, raw in enumerate(site.entities):
        x,y,_,_,kind,*_ = checkpoint.ENTITY.unpack(raw)
        if kind in (10,15,16) and abs(x-X)<70 and abs(y-Y)<66:
            site.entities[i] = bytes(len(raw))
    for x0,y0,x1,y1,z,_ in decks:
        x, y = rotate((x0+x1)//2, (y0+y1)//2)
        w, h = rotate(x1-x0, y1-y0)
        site.entity(X+x, Y+y, 0, 15, (z-1)*10, abs(w)*5//2, abs(h)*5//2, 5)
    (folder/'block.cgz').write_bytes(site.encode())
    rotated = []
    for x,y,z in points:
        u, v = rotate(x,y)
        rotated.append((X+u,Y+v,z))
    write_routes(folder/'block.routes', rotated, edges)
    return dict(origin=[X,Y], decks=decks, span=span, turns=turns, inset=inset,
                nodes=len(points), edges=sum(map(len,edges))//2)
