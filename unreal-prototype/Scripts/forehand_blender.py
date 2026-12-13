"""Build an editable forehand action and bake its controls for Unreal."""
import math
from pathlib import Path
import sys

import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from footwork import Rally, add, ease, foot, mix, root, unit

rally = Rally()
scene = bpy.context.scene
scene.render.fps = 60
scene.frame_start, scene.frame_end = 285, 464
scene.unit_settings.scale_length = .01
for obj in list(scene.objects):
    bpy.data.objects.remove(obj, do_unlink=True)


def control(name, keys):
    obj = bpy.data.objects.new(name, None)
    scene.collection.objects.link(obj)
    obj.empty_display_type = "ARROWS"
    obj.empty_display_size = 10
    for frame, x, y, z, *angles in keys:
        obj.location = (x,y,z)
        obj.keyframe_insert(data_path="location", frame=frame)
        if angles:
            obj.rotation_euler = (0, math.radians(angles[1] if len(angles)>1 else 0), math.radians(angles[0]))
            obj.keyframe_insert(data_path="rotation_euler", frame=frame)
    return obj


for name, frame in [("Split",313), ("Load left",322), ("Crossover",342), ("Brake",355),
                    ("Outside leg",374), ("Contact",383), ("Catch",395), ("Recover",417)]:
    scene.timeline_markers.new(name, frame=frame)

# Feet use court coordinates relative to the baseline. Keep identical keys through stance.
left = control("Left sole", [
    (290,4,-88,0,-12,0),(306,4,-88,0,-12,0),(310,4,-88,0,-12,18),
    (314,4,-99,6,-15,10),(318,3,-108,0,-16,6),(321,3,-108,0,-16,0),
    (327,3,-108,0,-16,0),(329,3,-108,0,-16,39),(336,16,-48,21,30,48),
    (341,18,45,9,60,15),(344,14,78,0,69,6),(346,14,78,0,69,0),
    (350,14,78,0,69,0),(354,14,78,0,69,51),(359,24,125,16,46,42),
    (364,16,165,0,22,7),(367,16,165,0,22,0),(375,16,165,0,22,0),
    (380,16,165,0,22,25),(386,26,180,18,1,31),(390,31,174,16,-14,23),
    (395,25,155,0,-26,12),(398,25,155,0,-26,0),(405,25,155,0,-26,0),
    (409,25,155,0,-26,29),(413,19,133,12,-46,24),(417,5,94,0,-39,0),
    (429,5,94,0,-39,0),(435,4,65,6,-22,12),(440,4,47,0,-13,0),
    (450,4,47,0,-13,0),(455,4,39,4,-18,5),(460,4,36,0,-16,0)])
right = control("Right sole", [
    (290,-4,-39,0,12,0),(306,-4,-39,0,12,0),(310,-4,-39,0,12,18),
    (314,-5,-33,6,17,8),(317,-6,-28,0,18,5),(320,-6,-28,0,18,0),
    (324,-6,-28,0,18,0),(328,-9,-27,7,38,17),(333,-12,-4,0,55,3),
    (336,-12,-4,0,55,0),(341,-12,-4,0,55,0),(345,-12,-4,0,55,49),
    (350,-15,66,21,71,47),(354,-13,160,7,72,4),(356,-13,186,0,69,0),
    (366,-13,186,0,69,0),(369,-13,186,0,69,15),(372,-20,212,6,58,9),
    (375,-24,243,0,56,0),(381,-24,243,0,56,0),(385,-24,243,0,56,37),
    (390,-11,250,11,28,45),(395,0,249,6,17,20),(400,1,230,0,11,0),
    (406,1,230,0,11,0),(412,1,230,0,11,46),(418,-4,168,18,-30,43),
    (426,-5,116,0,-8,9),(430,-5,116,0,-8,0),(439,-5,116,0,-8,0),
    (445,-4,106,5,10,12),(450,-4,106,0,12,0),(455,-4,114,4,16,4),(460,-4,117,0,16,0)])

# Upper controls travel with the player. Positive Y is the forehand side.
pelvis = control("Pelvis", [
    (290,0,0,86,0),(305,-3,0,78,0),(313,1,0,96,0),(321,-5,-6,68,4),
    (328,-1,6,76,24),(334,0,6,82,47),(338,0,3,75,56),(343,1,2,84,66),
    (348,0,0,77,69),(354,-4,0,82,63),(361,-7,7,70,55),(367,-5,1,77,51),
    (374,-9,15,65,60),(378,-6,16,68,45),(383,2,9,79,4),(388,10,2,93,-33),
    (391,12,-5,95,-46),(395,12,-13,88,-51),(400,6,-15,72,-41),
    (405,2,-8,76,-29),(412,1,-7,84,-30),(418,-3,-5,81,-32),(424,-5,0,70,-19),
    (433,-3,0,81,-7),(441,0,0,87,0),(448,-3,0,79,0),(454,1,0,92,0),(461,-4,0,72,0)])
spine = control("Chest direction", [
    (290,12,0,46,0),(305,17,0,45,0),(314,10,0,47,0),(321,19,5,43,6),
    (329,14,19,42,33),(340,9,17,44,65),(350,10,11,45,82),(361,12,6,46,92),
    (370,12,4,46,100),(375,15,8,44,104),(379,17,7,44,88),(383,16,6,45,38),
    (386,12,4,46,-8),(390,12,-5,46,-53),(395,14,-9,45,-74),(401,15,-13,43,-71),
    (408,14,-16,43,-41),(416,13,-11,44,-19),(424,18,1,44,-10),
    (438,12,1,46,0),(450,15,0,44,0),(462,17,0,44,0)])
free_arm = control("Left hand", [
    (290,24,-24,-32),(305,34,-19,-22),(320,34,-19,-21),(329,36,1,-14),
    (341,30,29,-8),(355,19,49,-2),(369,7,57,2),(375,10,58,5),
    (379,26,47,6),(383,36,14,2),(387,34,-15,-2),(392,24,-25,-12),
    (399,19,-30,-17),(410,33,-34,-22),(423,36,-19,-15),(446,32,-17,-17),(463,26,-23,-28)])
grip = control("Right palm", [
    (290,36,7,-21),(306,41,9,-15),(321,39,11,-12),(332,31,32,-9),
    (344,0,51,0),(358,-31,44,6),(370,-45,33,10),(375,-48,33,1),
    (379,-38,37,-21),(383,19,36,-44),(386,39,39,-43),(391,50,12,-18),
    (396,30,-23,15),(400,15,-29,20),(405,17,-30,16),(411,36,-22,-5),
    (420,42,3,-16),(432,39,11,-16),(446,39,10,-15),(463,36,8,-20)])
shaft = control("Shaft direction", [
    (290,56,33,74),(320,53,30,80),(336,10,52,86),(350,-29,41,85),(368,-58,37,72),
    (374,-85,45,31),(379,-69,58,-31),(383,16,98,-16),(387,62,72,41),
    (391,70,6,73),(395,12,-65,75),(400,-80,-54,26),(405,-91,-41,4),
    (414,-15,9,96),(424,47,32,83),(445,56,33,74)])


def sole(obj):
    x, y, z = obj.location
    return foot(x-1220, y, z, math.degrees(obj.rotation_euler.z), math.degrees(obj.rotation_euler.y))


def pose(f):
    scene.frame_set(f)
    base = rally.base[f]
    hip = add(rally.position(f), pelvis.location)
    chest = add(hip, [48*x for x in unit(spine.location)])
    lx, ly, lz, la, lh = sole(left)
    rx, ry, rz, ra, rh = sole(right)
    freedom = ease(1, 7, 383-f) if f < 383 else ease(2, 10, f-383)
    hand = mix(base[9:12], add(chest, grip.location), freedom)
    axis = unit(mix(base[18:21], unit(shaft.location), freedom))
    hips, turn = (math.degrees(obj.rotation_euler.z) for obj in (pelvis,spine))
    return [*hip,*chest,*add(chest,free_arm.location),*hand,lx,ly,lz,rx,ry,rz,
            *axis,*base[21:24],la,ra,hips,turn,turn*.23 + 20*ease(372,383,f)*(1-ease(386,400,f)),lh,rh]


rally.export("C", pose)
scene.frame_set(375)
bpy.ops.wm.save_as_mainfile(filepath=str(root / "Forehand.blend"))
