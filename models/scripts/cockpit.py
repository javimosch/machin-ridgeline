# The player's cockpit frame. Eye at the origin, +x forward, +y left, z up, metres. Original layout.
import math
frame = 'mat("frame", color=(0.13,0.17,0.10), metallic=0.3, roughness=0.65)'      # interior green
trim = 'mat("trim", color=(0.30,0.20,0.10), metallic=0.1, roughness=0.8)'        # leather
panel = 'mat("panel", color=(0.045,0.045,0.04), metallic=0.3, roughness=0.6)'
knob = 'mat("knob", color=(0.30,0.32,0.36), metallic=0.8, roughness=0.3)'
lamp = 'mat("lamp", color=(1.0,0.45,0.1), emissive=(1.0,0.4,0.05), emissive_strength=2.0)'
def pts(l): return "[" + ", ".join("(%.3f,%.3f,%.3f)" % p for p in l) + "]"
L = []
# glareshield across the bottom of the view, with a raised hood in the middle
L.append(f'shield = box(0.22, 1.9, 0.05, at=(0.98, 0, -0.335)) | {frame}')
L.append(f'hood = box(0.16, 0.44, 0.05, at=(0.97, 0, -0.29)) | {frame}')
L.append(f'face = box(0.05, 1.9, 0.52, at=(0.92, 0, -0.61)) | {panel}')
L.append(f'lip = box(0.03, 1.9, 0.014, at=(0.88, 0, -0.362)) | {trim}')
# instrument bezels: airspeed, compass, altimeter (the HUD draws inside them)
for k, (y, r) in enumerate(((0.267, 0.085), (0.0, 0.108), (-0.267, 0.085))):
    L.append(f'bezel_{k} = torus({r}, 0.012) | rot(0,90,0) | move(0.885, {y}, -0.54) | {knob}')
    L.append(f'dial_{k} = cyl({r}, 0.01, segs=32, axis=x, at=(0.893, {y}, -0.54)) | {frame}')
    for c in range(4):
        a = math.pi / 4 + c * math.pi / 2
        L.append(f'screw_{k}{c} = sphere(0.008) | move(0.884, {y} + {(r + 0.028) * math.cos(a):.3f}, -0.54 + {(r + 0.028) * math.sin(a):.3f}) | {knob}')
for s, n in ((1, "l"), (-1, "r")):
    L.append(f'console_{n} = box(0.62, 0.34, 0.06, at=(0.66, {s*0.90}, -0.52)) | {panel}')
    L.append(f'wall_{n} = box(0.95, 0.05, 0.40, at=(0.55, {s*1.06}, -0.66)) | {frame}')
    for i in range(4):
        L.append(f'slot_{n}{i} = box(0.012, 0.20, 0.012, at=(0.89, {s*0.62}, {-0.47 - i*0.035})) | {knob}')
    L.append(f'grip_{n} = cyl(0.022, 0.09, segs=12, at=(0.80, {s*0.80}, -0.45)) | {lamp if s < 0 else trim}')
    L.append(f'post_{n} = tube({pts([(0.95, s*0.62, -0.32), (0.93, s*0.72, 0.12), (0.90, s*0.60, 0.50)])}, r=0.030) | {frame}')
    L.append(f'edge_{n} = tube({pts([(0.95, s*0.66, -0.32), (0.93, s*0.765, 0.12), (0.90, s*0.645, 0.53)])}, r=0.012) | {trim}')
    L.append(f'sill_{n} = tube({pts([(0.98, s*0.62, -0.33), (0.55, s*0.80, -0.36), (0.0, s*0.86, -0.40)])}, r=0.045) | {trim}')
    L.append(f'base_{n} = box(0.10, 0.10, 0.09, at=(0.94, {s*0.62}, -0.31)) | {knob}')
    L.append(f'lamp_{n} = cyl(0.016, 0.03, segs=10, at=(0.93, {s*0.50}, -0.29)) | {lamp}')
    for i in range(5):
        L.append(f'bolt_{n}{i} = sphere(0.008) | move({0.918 - i*0.002}, {s*(0.652 + 0.016*i)}, {-0.24 + i*0.08}) | {knob}')
    for i in range(6):
        L.append(f'key_{n}{i} = box(0.02, 0.05, 0.024, at=(0.89, {s*(0.27 + i*0.066)}, -0.385)) | {knob}')
L.append(f'bow = tube({pts([(0.90, 0.60, 0.50), (0.90, 0.32, 0.60), (0.90, 0.0, 0.625), (0.90, -0.32, 0.60), (0.90, -0.60, 0.50)])}, r=0.028) | {frame}')
# reflector gunsight on the hood, and the flat armoured windscreen it looks through
L.append(f'sight = box(0.07, 0.09, 0.05, at=(0.90, 0, -0.245)) | {panel}')
L.append(f'sightring = torus(0.030, 0.006) | rot(0,90,0) | move(0.88, 0, -0.195) | {knob}')
for s, n in ((1, "l"), (-1, "r")):
    L.append(f'screen_{n} = tube({pts([(0.97, s*0.20, -0.31), (0.91, s*0.30, 0.60)])}, r=0.014) | {frame}')
print("\n".join(L))
