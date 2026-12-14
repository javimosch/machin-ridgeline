#!/usr/bin/env python3
"""fighter.py {ours|theirs} {body|wingl|wingr|tail|prop}: a piston fighter as a forma script, in parts that can
be shot off. +x forward, +y left, z up, metres. Original designs and invented markings."""
import sys
side, part = sys.argv[1], sys.argv[2]
def mat(name, rgb, metal=0.25, rough=0.6): return f'mat("{name}", color=({rgb[0]},{rgb[1]},{rgb[2]}), metallic={metal}, roughness={rough})'
ours = side == "ours"
paint = mat("paint", (0.23, 0.30, 0.13) if ours else (0.36, 0.40, 0.44))
belly = mat("under", (0.48, 0.60, 0.70) if ours else (0.20, 0.24, 0.18))
nose = mat("nose", (0.85, 0.65, 0.05) if ours else (0.55, 0.08, 0.05))
dark = mat("dark", (0.04, 0.04, 0.05), 0.5, 0.4)
glass = mat("glass", (0.30, 0.45, 0.55), 0.7, 0.1)
mark = mat("mark", (0.03, 0.10, 0.45) if ours else (0.02, 0.02, 0.02))
ring = mat("ring", (0.90, 0.88, 0.80))
def flat_part(name, pts, z0, z1, m):
    return f'{name} = extrude2d([{", ".join("(%.2f,%.2f)" % p for p in pts)}], {z0}, {z1}) | flat() | {m}'
L = []
if part == "body":
    def ring_at(z, w, h, c): return f'({z}, [({c - h},0.0),({c - h * 0.7},{w * 0.75}),({c},{w}),({c + h * 0.7},{w * 0.75}),({c + h},0.0),({c + h * 0.7},{-w * 0.75}),({c},{-w}),({c - h * 0.7},{-w * 0.75})])'
    # the loft runs along z, then is laid down along x: its profile x becomes -z of the plane
    secs = [ring_at(-4.6, 0.06, 0.12, -0.25), ring_at(-2.0, 0.34, 0.45, -0.1), ring_at(0.3, 0.55, 0.72, 0.0), ring_at(2.6, 0.56, 0.62, 0.02), ring_at(4.1, 0.50, 0.50, 0.0)]
    L.append(f'body = loft([{", ".join(secs)}], segs=8) | rot(0,90,0) | flat() | {paint}')
    L.append(f'spinner = loft([(4.1, [(0.34,0),(0,0.34),(-0.34,0),(0,-0.34)]), (4.85, [(0.03,0),(0,0.03),(-0.03,0),(0,-0.03)])], segs=12) | rot(0,90,0) | flat() | {nose}')
    L.append(f'cowl = cyl(0.53, 0.45, segs=16, axis=x, at=(3.85, 0, 0.0)) | {nose}')
    L.append(f'canopy = sphere(0.45) | scale(2.2, 0.75, 0.85) | move(0.35, 0, 0.68) | {glass}')
    L.append(f'frame = box(0.07, 0.68, 0.30, at=(0.35, 0, 0.90)) | {dark}')
    for s, n in ((1, "l"), (-1, "r")):
        L.append(f'exhaust_{n} = box(1.1, 0.10, 0.12, at=(2.7, {s * 0.57}, 0.22)) | {dark}')
        L.append(f'band_{n} = box(0.55, 0.04, 0.55, at=(-1.6, {s * 0.36}, -0.08)) | {ring}')
        L.append(f'badge_{n} = box(0.30, 0.05, 0.30, at=(-1.6, {s * 0.37}, -0.08)) | rot(0,0,0) | {mark}')
elif part in ("wingl", "wingr"):
    s = 1 if part == "wingl" else -1
    if ours:      # rounded tips
        out = [(1.55, 0.4), (1.45, 2.4), (1.05, 4.2), (0.45, 5.35), (-0.25, 5.75), (-0.75, 5.35), (-1.05, 4.0), (-1.20, 0.4)]
    else:         # straight taper, square tips
        out = [(1.60, 0.4), (0.75, 5.5), (-0.55, 5.5), (-1.15, 0.4)]
    pts = [(x, s * y) for x, y in out]
    if s < 0: pts.reverse()
    L.append(flat_part('wing', pts, -0.36, -0.20, paint))
    L.append(f'gun = cyl(0.05, 0.7, segs=8, axis=x, at=(1.55, {s * 2.1}, -0.28)) | {dark}')
    L.append(f'disc = cyl(0.62, 0.04, segs=24, at=(0.05, {s * 3.7}, -0.18)) | {ring}')
    L.append(f'eye = cyl(0.34, 0.06, segs={4 if ours else 3}, at=(0.05, {s * 3.7}, -0.17)) | {mark}')
    L.append(f'underside = box(0.9, 3.4, 0.03, at=(0.05, {s * 2.6}, -0.37)) | {belly}')
elif part == "tail":
    L.append(flat_part('stab', [(-3.55, 0.0), (-4.15, 2.1), (-4.75, 2.1), (-4.65, 0.0), (-4.75, -2.1), (-4.15, -2.1)], -0.22, -0.12, paint))
    L.append(f'fin = extrude2d([(-3.3,0.0),(-4.3,1.55),(-4.9,1.55),(-4.8,0.0)], -0.06, 0.06) | rot(90,0,0) | move(0, 0, 0.0) | flat() | {paint}')
    L.append(f'flash = box(0.35, 0.16, 0.7, at=(-4.45, 0, 0.75)) | {nose}')
else:             # three blades, turned by the game
    import math
    for i in range(3):
        L.append(f'blade_{i} = box(0.05, 0.17, 1.55, at=(4.45, 0, 0.90)) | rot({i * 120},0,0) | {dark}')
print("\n".join(L))
