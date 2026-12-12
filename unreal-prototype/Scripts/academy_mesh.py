"""Run with Blender in background mode. Court coordinates are metres, +X down court."""
import math
import random
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector

root = Path(__file__).resolve().parents[1]
out = root / "Saved" / "Academy"
out.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
random.seed(82)
rand = random.uniform
verts, faces, slots, colors = [], [], [], {}


def face(points, color):
    if color not in colors:
        colors[color] = len(colors)
    slots.append(colors[color])
    start = len(verts)
    verts.extend((x, -y, z) for x, y, z in points)
    faces.append(tuple(reversed(range(start, len(verts)))))


def box(c, size, color):
    p = [Vector(c) + Vector([s * (.5 if i & (1 << j) else -.5)
                             for j, s in enumerate(size)]) for i in range(8)]
    for indices in [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4),
                    (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]:
        face([p[i] for i in indices], color)


def rod(a, b, r, color, n=8):
    a, b = Vector(a), Vector(b)
    axis = (b - a).normalized()
    u = axis.orthogonal().normalized() * r
    v = axis.cross(u)
    ring = [u * math.cos(i * math.tau/n) + v * math.sin(i * math.tau/n) for i in range(n)]
    for i, q in enumerate(ring):
        p = ring[i-1]
        face([a+p, a+q, b+q, b+p], color)
    face([b+p for p in ring], color)
    face([a+p for p in reversed(ring)], color)


white, steel, mesh = "f5f3e6", "182223", "101719"
wood = ["ad6635", "94592f", "bd7843", "78452e"]
leaf = ["536329", "697c36", "354d27", "88933b", "39472a"]
box((0, 0, -.08), (40, 22, .15), "57765e")
box((0, 0, -.01), (23.77, 10.97, .02), "285293")
for s in (-1, 1):
    box((11.835*s, 0, .001), (.1, 10.97, .002), white)
    box((11.735*s, 0, .001), (.1, .05, .002), white)
    for y in (4.09, 5.46):
        box((0, s*y, .001), (23.57, .05, .002), white)
    box((6.375*s, 0, .001), (.05, 8.13, .002), white)
box((0, 0, .001), (12.7, .05, .002), white)

span = 5.485 + .914


def top(y):
    return .914 + (.156 * (y/span)**2)


for y in (-span, span):
    rod((0, y, 0), (0, y, 1.09), .041, steel, 16)
    rod((0, y, 0), (0, y, .03), .095, steel, 16)
    rod((0, y, 1.09), (0, y, 1.11), .045, "455557", 16)
for i in range(32):
    a, b = span*(i/16-1), span*((i+1)/16-1)
    face([(0,a,.015), (0,b,.015), (0,b,top(b)-.055), (0,a,top(a)-.055)], mesh)
    box((0,(a+b)/2,(top(a)+top(b))/2-.0275),(.016,b-a+.002,.055),white)
box((0, 0, .457), (.012, .05, .914), white)

for s in (-1, 1):
    for i in range(9):
        y = (i-4)*2.5
        rod((19*s,y,0), (19*s,y,3.86), .038, steel)
        if i < 8:
            box((19*s, y+1.25, 1.76), (.025, 2.49, 3.42), "143e35")
    box((19*s, 0, 3.82), (.065, 20, .055), steel)
    for i in range(16):
        x = -19+i*2.375
        if s < 0 and -10 < x < 9:
            continue
        rod((x,10*s,0), (x,10*s,3.85), .034, steel)
        box((x+1.1875, 10*s, 1.7), (2.37,.03,3.3), "174137")
        box((x+1.1875, 10*s, 3.82), (2.375,.055,.055), steel)

box((0,-13,.12), (20,6.4,.26), "d5be9a")
box((0,-14,2), (19,5,3.6), "e0ceb2")
box((0,-12.8,4.06), (20.8,8,.36), "e5d6bd")
box((0,-12.8,3.85), (20.7,7.98,.1), wood[0])
for i in range(16):
    x = -9.375+1.25*i
    box((x,-11.45,2), (1.24,.12,3.54), "25424a")
    box((x-.6,-11.32,2), (.075,.16,3.62), steel)
    if i % 4 == 0:
        box((x,-9.6,2), (.18,.18,3.7), wood[1])
for i in range(34):
    box((-9.34+i*.17,-11.05,2), (.08,.38,3.65), random.choice(wood))
for x in (-5, 5):
    for i in range(7):
        box((x,-8.9+.08*i,.48), (2,.068,.045), random.choice(wood))
    for dx in (-.8,.8):
        box((x+dx,-8.66,.23), (.055,.5,.46), steel)


def plant(base, length, palette, count, palm=False):
    for i in range(count):
        angle = i*2.4
        direction = Vector((math.cos(angle), math.sin(angle), 0))
        across = Vector((-direction.y, direction.x, 0))
        scale = length * rand(.65,1.2)
        lift = rand(.1,1.4)
        color = random.choice(palette)
        def spine(t):
            z = lift*t - (1.05 if palm else .18)*t*t
            return Vector(base) + scale*(direction*t + Vector((0,0,z)))
        if palm:
            for j in range(12):
                a, b = spine(j/12), spine((j+1)/12)
                for sign in (-1,1):
                    tip = spine((j+3)/14) + across*sign*scale*.13*math.sin((j+1)*.23)
                    tip.z -= .14
                    face([a,b,tip], color)
        else:
            face([base,spine(.4)-across*scale*.08,spine(1),spine(.4)+across*scale*.08],color)


for x, y, h in [(9,11,9), (12,12,10.3), (15.5,11,8), (18,-12,8), (-7,12,10)]:
    for i in range(40):
        rod((x,y,i*h/40), (x,y,(i+1)*h/40), .17+rand(0,.025), random.choice(wood))
    plant((x,y,h), 2.9, leaf, 44, True)
for i in range(78):
    plant((rand(-18,18),rand(9.2,9.95),0),rand(.28,.85),["698058","839970","456749"],26)
for i in range(240):
    plant((rand(20,24),rand(-22,22),rand(2.9,4.2)),rand(.45,.97),leaf,38)

geo = bpy.data.meshes.new("Academy")
geo.from_pydata(verts, [], faces)
for color in colors:
    geo.materials.append(bpy.data.materials.new("C_"+color))
geo.polygons.foreach_set("material_index",slots)
uv = geo.uv_layers.new()
for poly in geo.polygons:
    axes = [i for i in range(3) if i != max(range(3),key=lambda i: abs(poly.normal[i]))]
    for idx in poly.loop_indices:
        p = geo.vertices[geo.loops[idx].vertex_index].co
        tile = .32 if poly.material_index == colors[mesh] else 3
        uv.data[idx].uv = tuple(p[i]/tile for i in axes)
obj = bpy.data.objects.new("Academy",geo)
bpy.context.collection.objects.link(obj)
bpy.ops.export_scene.fbx(filepath=str(out/"AcademyCourt.fbx"), use_triangles=True, add_leaf_bones=False)


def save(name, pixels):
    h,w = pixels.shape[:2]
    img = bpy.data.images.new(name,width=w,height=h)
    img.pixels.foreach_set(pixels.astype("float32").ravel())
    img.filepath_raw = str(out/(name+".png"))
    img.file_format = "PNG"
    img.save()


rng = np.random.default_rng(86)
noise = rng.normal(.8,.108,(1024,1024))
for n in (8,32,128):
    noise += np.repeat(np.repeat(rng.normal(0,.012,(n,n)),1024//n,0),1024//n,1)
save("Grain",np.stack([noise]*3+[np.ones_like(noise)],axis=2))
grid = np.indices((256,256))
cord = (grid % 32 < 3).any(axis=0).astype(float)
save("Cord",np.stack([cord]*3+[np.ones_like(cord)],axis=2))
reference = root / "Saved/Concepts/academy.png"
if reference.exists():
    photo = bpy.data.images.load(str(reference))
    w,h = photo.size
    pixels = np.array(photo.pixels[:]).reshape(h,w,4)
    ridge = pixels[-int(h*.34):,:,:]
    sky = np.tile(ridge[-1:,:,:], (160,1,1))
    save("Range",np.concatenate((ridge,sky)))
elif not (root / "Content/Academy/Range.uasset").exists():
    raise FileNotFoundError(reference)
