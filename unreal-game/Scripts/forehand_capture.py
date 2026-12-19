"""Offline calibration of Lublin 3DTennisDS 4F4 onto the UEFN mannequin."""

import sys
from pathlib import Path
from zipfile import ZipFile

import numpy as np
from scipy.spatial.transform import Rotation
from scipy.ndimage import gaussian_filter1d

sys.path.append(str(Path(__file__).resolve().parents[2] / "unreal-prototype" / "Scripts"))
import optical_capture as optical


ARCHIVE = optical.ROOT / "raw" / "tp4_fhb.zip"
MEMBER = "tp4_fhb/s4/tp4_fhb_s4.c3d"
COURT = Rotation.from_euler("z", -90, degrees=True)


def basis(first, second):
    x = optical.unit(first)
    z = optical.unit(np.cross(x, second))
    return Rotation.from_matrix(np.stack((x, np.cross(z, x), z), axis=-1))


def interpolate(a, b, weight):
    return a * Rotation.from_rotvec((a.inv() * b).as_rotvec() * weight)


def capture():
    if not ARCHIVE.exists():
        raise FileNotFoundError(f"4F4 needs the local 3DTennisDS archive at {ARCHIVE}")
    with ZipFile(ARCHIVE) as archive:
        points = optical.read_c3d(archive.read(MEMBER))
    tracks, strike, info = optical.convert(points, 1)
    if info["flags"] or info["mirrored"] or info["head_reversed"]:
        raise ValueError(f"Unexpected 4F4 capture: {info}")
    return points, tracks, strike


def retarget(reference):
    points, tracks, strike = capture()
    rest = {name: COURT.apply(position) for name, (_, position, _) in reference.items()}
    bind = {name: COURT * Rotation.from_quat(q) for name, (_, _, q) in reference.items()}

    def axis(segment, key):
        return optical.unit(points[segment + key] - points[segment + "O"])

    def align(parent, child, rest_guide, aim, guide):
        return basis(aim, guide) * basis(rest[child] - rest[parent], rest_guide).inv()

    pelvis = basis(axis("PEL", "A"), -axis("PEL", "L"))
    chest = basis(axis("TRX", "A"), axis("TRX", "L"))
    head = basis(axis("HED", "A"), -axis("HED", "L"))
    pose = {"pelvis": pelvis, "head": head}
    for i in range(1, 6):
        pose[f"spine_0{i}"] = interpolate(pelvis, chest, i / 5)
    links = ["pelvis"] + [f"spine_0{i}" for i in range(1, 6)]
    spine = sum(pose[a].apply(rest[b] - rest[a]) for a, b in zip(links, links[1:]))
    shoulders = (tracks[:, 9] + tracks[:, 17]) / 2 - tracks[:, 0]
    # Preserve the captured twist while aiming the shorter mannequin spine at the shoulder midpoint.
    right = chest.apply([0, 1, 0])
    tilt = basis(shoulders, right) * basis(spine, right).inv()
    for name in links[1:-1]:
        pose[name] = tilt * pose[name]
    for i in range(1, 3):
        pose[f"neck_0{i}"] = interpolate(chest, head, i / 3)

    forward = np.array([1., 0., 0.])
    for side in ("l", "r"):
        prefix = side.upper()
        thigh, calf, foot = [part + "_" + side for part in ("thigh", "calf", "foot")]
        clavicle, upper, lower, hand = [part + "_" + side for part in ("clavicle", "upperarm", "lowerarm", "hand")]
        pose[thigh] = align(thigh, calf, forward, -axis(prefix + "FE", "P"), axis(prefix + "FE", "A"))
        pose[calf] = align(calf, foot, forward, -axis(prefix + "TI", "P"), axis(prefix + "TI", "A"))
        # The toe and heel markers sit at different heights on a flat shoe.
        toe = -axis(prefix + "FO", "P")
        flat = points[prefix + "HEE"][:, 2] < 10
        pitch = np.median(np.arcsin(toe[flat, 2]))
        pose[foot] = basis(toe, np.cross([0, 0, 1], toe)) * Rotation.from_euler("y", pitch)
        pose[clavicle] = align(clavicle, upper, forward, -axis(prefix + "CL", "P"), axis(prefix + "CL", "A"))
        hinge = np.cross(rest[lower] - rest[upper], rest[hand] - rest[lower])
        pose[upper] = align(upper, lower, hinge, -axis(prefix + "HU", "P"), -axis(prefix + "HU", "L"))
        pose[lower] = align(lower, hand, hinge, -axis(prefix + "RA", "P"), -axis(prefix + "RA", "L"))

    pose["hand_l"] = align("hand_l", "middle_01_l", rest["index_01_l"] - rest["pinky_01_l"],
                           -axis("LHN", "P"), -axis("LHN", "L"))
    # Use the rigid marker fit for the striking hand. Its local axes are the grip in Racket.cpp.
    racket = basis(tracks[:, 23] - tracks[:, 22], tracks[:, 24])
    grip = basis(np.array([-.42, 0, .91]), np.array([0, 1., 0]))
    pose["hand_r"] = racket * grip.inv() * bind["weapon_r"].inv()

    # 4F4 has no finger tracks. These are editable knuckle offsets around the game handle.
    fingers = {"index": (67, 57, 101), "middle": (89, 71, 116), "ring": (95, 66, 119),
               "pinky": (109, 57, 105), "thumb": (0, 12, 0)}
    handle = bind["weapon_r"].apply(optical.unit(np.array([-.3, 0, 1.])))
    for finger, angles in fingers.items():
        if finger != "thumb":
            pose[f"{finger}_metacarpal_r"] = pose["hand_r"]
        for joint, degrees in enumerate(angles, 1):
            curl = Rotation.from_rotvec(-np.deg2rad(degrees) * handle)
            pose[f"{finger}_0{joint}_r"] = pose["hand_r"] * curl

    origin = tracks[0, 0] * [1, 1, 0]
    hips = tracks[:, 0] - origin
    root = hips * [1, 1, 0]
    locations = {"root": root, "pelvis": hips}
    for bone, (parent, _, _) in reference.items():
        if bone in pose and bone != "pelvis":
            locations[bone] = locations[parent] + pose[parent].apply(rest[bone] - rest[parent])

    soles = []
    for side in ("l", "r"):
        foot, ball = "foot_" + side, "ball_" + side
        ankle = locations[foot]
        toe = ankle + pose[foot].apply(rest[ball] - rest[foot])
        soles.extend((ankle[:, 2] - rest[foot][2], toe[:, 2] - rest[ball][2]))
    floor = gaussian_filter1d(np.min(soles, axis=0), 1.5)
    for name, location in locations.items():
        if name != "root":
            location[:, 2] -= floor

    rotations = {"root": COURT}
    rotations.update({name: motion * bind[name] for name, motion in pose.items()})
    result = {}
    for name, rotation in rotations.items():
        parent = reference[name][0]
        if name == "root":
            translations = COURT.inv().apply(root)
            local = Rotation.identity(len(root))
        else:
            inverse = rotations[parent].inv()
            translations = inverse.apply(locations[name] - locations[parent])
            local = inverse * rotation
        keys = local.as_quat()
        keys[1:] *= np.cumprod(np.where((keys[1:] * keys[:-1]).sum(axis=1) < 0, -1, 1))[:, None]
        if not np.isfinite(translations).all() or not np.isfinite(keys).all():
            raise ValueError(f"Invalid track for {name}")
        result[name] = translations, keys
    return result, strike
