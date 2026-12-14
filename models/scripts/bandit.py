# Enemy interceptor, forma script generator. +x forward, z up, metres. An original design: twin tail booms, forward-swept canard.
def wing(name, pts, z0, z1, mat):
    return f'{name} = extrude2d([{", ".join(f"({x},{y})" for x, y in pts)}], {z0}, {z1}) | flat() | {mat}'
hull = 'mat("hull", color=(0.55,0.16,0.12), metallic=0.3, roughness=0.5)'
dark = 'mat("dark", color=(0.10,0.11,0.13), metallic=0.4, roughness=0.4)'
glass = 'mat("glass", color=(0.95,0.72,0.25), metallic=0.6, roughness=0.15)'
glow = 'mat("glow", color=(1.0,0.55,0.15), emissive=(1.0,0.5,0.1), emissive_strength=3.0)'
L = [f'body = loft([(-4.2, [(0.55,0.0),(0.0,0.55),(-0.55,0.0),(0.0,-0.55)]), (0.0, [(0.75,0.0),(0.0,0.95),(-0.75,0.0),(0.0,-0.7)]), (3.0, [(0.45,0.0),(0.0,0.6),(-0.45,0.0),(0.0,-0.4)]), (5.6, [(0.04,0.0),(0.0,0.05),(-0.04,0.0),(0.0,-0.04)])], segs=12) | rot(0,90,0) | flat() | {hull}',
     wing('wings', [(1.0, 0.5), (-1.9, 5.6), (-3.1, 5.6), (-2.6, 0.5), (-2.6, -0.5), (-3.1, -5.6), (-1.9, -5.6), (1.0, -0.5)], -0.12, 0.06, hull),
     wing('canard', [(4.1, 0.3), (3.3, 2.1), (2.8, 2.1), (3.0, 0.3), (3.0, -0.3), (2.8, -2.1), (3.3, -2.1), (4.1, -0.3)], -0.05, 0.05, dark)]
for s, n in ((1, "l"), (-1, "r")):
    L.append(f'boom_{n} = cyl(0.34, 5.2, segs=10, axis=x, at=(-3.0, {s*2.1}, 0.0)) | {dark}')
    L.append(f'nozzle_{n} = cyl(0.27, 0.12, segs=10, axis=x, at=(-5.64, {s*2.1}, 0.0)) | {glow}')
    L.append(f'fin_{n} = extrude2d([(-4.0,0.0),(-5.2,1.9),(-5.9,1.9),(-5.6,0.0)], -0.06, 0.06) | rot(90,0,0) | move(0, {s*2.1}, 0.2) | flat() | {dark}')
L.append(f'canopy = sphere(0.55) | scale(2.3, 0.85, 0.8) | move(1.5, 0, 0.62) | {glass}')
print("\n".join(L))
