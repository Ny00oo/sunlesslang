"""Exhaustive three-pixel reference for M4.17."""
def plan(cols):
    x, y, z = sorted(cols)
    choices = [[(x,z)], [(x,y),(z,z)], [(x,x),(y,z)], [(x,x),(y,y),(z,z)]]
    options = []
    for spans in choices:
        n = 4 * sum(b-a+1 for a,b in spans)
        if n <= 64:
            options.append(dict(reads=len(spans), pixel_bytes=n, spans=spans,
                                cost=64*len(spans)+2*n))
    return min(options, key=lambda x: (x["cost"], x["reads"]))
