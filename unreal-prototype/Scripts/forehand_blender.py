"""Build an editable forehand action and bake its controls for Unreal."""
import math
from pathlib import Path
import sys

import bpy
from mathutils import Quaternion, Vector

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
                    ("Outside leg",374), ("Contact",383), ("Landing",395), ("Recover",417), ("Left hand returns",428)]:
    scene.timeline_markers.new(name, frame=frame)

# Feet use court coordinates relative to the baseline. Keep identical keys through stance.
left = control("Left sole", [
    (290,4,-88,0,-12,0),(306,4,-88,0,-12,0),(310,4,-88,0,-12,18),
    (314,4,-99,6,-15,10),(318,3,-108,0,-16,6),(321,3,-108,0,-16,0),
    (327,3,-108,0,-16,0),(329,3,-108,0,-16,39),(336,16,-48,21,30,48),
    (341,18,45,9,60,15),(344,14,78,0,69,6),(346,14,78,0,69,0),
    (350,14,78,0,69,0),(354,14,78,0,69,51),(359,24,125,16,46,42),
    (364,16,165,0,22,7),(367,16,165,0,22,0),(375,16,165,0,22,0),
    (381,16,165,0,22,16),(388,24,174,10,0,25),(391,26,169,9,-12,19),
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
    (290,0,0,86,0),(305,-3,0,79,0),(313,1,0,91,0),(321,-5,-6,73,4),
    (328,-1,6,76,24),(334,0,6,82,47),(338,0,3,75,56),(343,1,2,84,66),
    (348,0,0,77,69),(354,-4,0,82,63),(361,-7,7,70,55),(367,-5,1,77,51),
    (373,-9,14,70,57),(377,-6,15,71,43),(383,-1,3,80,-1),(389,8,-1,90,-31),
    (392,11,-4,91,-40),(396,10,-11,84,-45),(401,6,-14,74,-38),
    (405,2,-8,76,-29),(412,1,-7,84,-30),(418,-3,-5,81,-32),(424,-5,0,70,-19),
    (433,-3,0,81,-7),(441,0,0,87,0),(448,-3,0,79,0),(454,1,0,92,0),(461,-4,0,72,0)])
spine = control("Chest direction", [
    (290,12,0,46,0),(305,17,0,45,0),(314,10,0,47,0),(321,19,5,43,6),
    (329,14,19,42,33),(340,9,17,44,65),(350,10,11,45,82),(361,12,6,46,92),
    (369,12,4,46,95),(373,15,8,44,97),(378,17,7,44,79),(383,14,4,46,27),
    (386,12,2,46,-9),(391,12,-5,46,-54),(396,14,-9,45,-71),(401,15,-13,43,-71),
    (408,14,-16,43,-41),(416,13,-11,44,-19),(424,18,1,44,-10),
    (438,12,1,46,0),(450,15,0,44,0),(462,17,0,44,0)])
free_arm = control("Left hand", [
    (290,24,-24,-32),(322,44,-3,-7),(335,29,34,3),(346,27,52,3),
    (360,24,68,-5),(369,23,71,-10),(374,42,64,-7),(378,58,39,-4),
    (382,50,-4,0),(385,32,-17,-1),(389,18,-20,-6),(395,10,-21,-12),
    (401,6,-22,-14),(408,8,-24,-17),(413,9,-30,-20),(418,19,-36,-15),(424,41,-14,-5),
    (446,42,-4,-7),(463,26,-23,-28)])
left_elbow = control("Left elbow guide", [
    (300,-9,-28,-40),(331,12,-28,-35),(345,32,-9,-21),(361,39,6,-14),
    (372,35,10,-13),(379,27,-27,-12),(384,0,-38,-18),(391,-21,-28,-34),
    (402,-19,-27,-31),(414,-20,-23,-39),(430,-10,-26,-38)])
palm = control("Left palm normal", [
    (300,-3,7,-6),(332,-8,3,-7),(354,-5,0,-10),(374,-2,0,-10),
    (381,2,7,-5),(387,0,10,-1),(399,-2,10,-4),(417,-2,5,-8),(432,-3,7,-6)])
right_elbow = control("Right elbow guide", [
    (300,-22,26,-39),(331,-42,6,-31),(345,-45,-10,-17),(364,-43,-24,-17),
    (374,-44,-15,-22),(379,-39,8,-23),(384,-26,23,-16),(388,-2,36,-11),
    (393,36,30,-7),(398,44,13,-4),(404,46,9,-6),(414,23,35,-20),
    (426,-18,30,-41),(442,-21,28,-40)])
grip = control("Right palm", [
    (290,36,7,-21),(305,36,2,-20),(313,34,2,-16),(321,35,3,-18),(331,26,23,-13),
    (343,1,40,-8),(355,-19,44,0),(366,-34,40,5),(373,-44,35,0),
    (377,-45,35,-17),(380,-22,39,-36),(383,21,46,-43),(386,40,43,-40),
    (389,52,28,-23),(392,57,3,0),(395,46,-24,15),(399,23,-43,16),
    (403,13,-44,11),(409,22,-40,1),(417,36,-17,-15),(426,37,2,-19),
    (440,34,2,-17),(448,33,4,-17),(463,36,8,-20)])
shaft = control("Shaft direction", [
    (290,56,33,74),(304,55,-15,82),(321,50,-13,85),(334,16,28,94),
    (347,-22,38,90),(360,-48,37,80),(371,-76,47,45),(376,-83,49,2),
    (379,-51,76,-39),(382,11,97,-23),(385,35,93,4),(389,63,55,55),
    (392,49,0,87),(395,-22,-32,92),(399,-93,-17,28),(403,-94,-12,-27),
    (409,-65,-27,70),(416,12,-23,95),(426,55,-15,82),(447,50,-13,85),(462,56,33,74)])
knuckles = control("Right hand direction", [
    (300,9,-6,3),(334,9,1,4),(346,6,9,3),(358,3,9,1),(370,-1,9,0),
    (376,1,7,-6),(381,5,1,-9),(384,4,0,-9),(387,8,-1,-6),
    (391,9,-5,0),(395,1,-10,5),(400,-3,-10,6),(406,-2,-10,3),
    (415,4,-10,1),(427,9,-6,3)])
gaze = control("Head yaw and pitch", [
    (299,0,-4,0),(327,7,-4,0),(346,16,-3,0),(369,22,-10,0),(377,34,-17,0),
    (383,43,-23,0),(387,40,-21,0),(395,9,-8,0),(402,-9,-3,0),(418,-5,-5,0),(444,0,-4,0)])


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
    freedom = ease(1, 4, 383-f) if f < 383 else ease(2, 5, f-383)
    hand = mix(base[9:12], add(chest, grip.location), freedom)
    axis = unit(mix(base[18:21], unit(shaft.location), freedom))
    hips, turn = (math.degrees(obj.rotation_euler.z) for obj in (pelvis,spine))
    face = Quaternion(Vector(axis), math.radians(-67.5)) @ knuckles.location
    face = mix(base[21:24], unit(face), freedom)
    support = 1 - ease(327,346,f) + ease(418,428,f)
    throat = add(hand,[16*x for x in axis])
    guide = mix(add(chest,free_arm.location),add(throat,[-2,-4,0]),support)
    return [*hip,*chest,*guide,*hand,lx,ly,lz,rx,ry,rz,
            *axis,*face,la,ra,hips,turn,gaze.location.x,lh,rh]


def arms(f):
    scene.frame_set(f)
    return [*left_elbow.location,*right_elbow.location,*palm.location,gaze.location.y]


rally.export("C", pose, arms)
scene.frame_set(375)
bpy.ops.wm.save_as_mainfile(filepath=str(root / "Forehand.blend"))
