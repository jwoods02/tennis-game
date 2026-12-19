"""Export saved tennis AnimSequences from Unreal for the local workstation."""
import hashlib
import json
import math
import re
from datetime import datetime, timezone
from itertools import pairwise
from pathlib import Path
from tempfile import NamedTemporaryFile

import unreal

GAME = Path(__file__).resolve().parents[1]
INDEX = GAME / "Saved/TennisStudio/animations.json"
ROOTS = ("/Game/Tennis", "/Game/Generated/StrokeStudio", "/Game/Generated/Takes")
LIB = unreal.AnimationLibrary
POSES = unreal.AnimPoseExtensions
FILM_FPS = 60


def peak_hip_change(pelvis_at, until):
    """Largest change in horizontal velocity across an animation frame, in m/s."""
    positions = (pelvis_at(f / FILM_FPS) for f in range(math.floor(until * FILM_FPS) + 1))
    steps = ((b.x - a.x, b.y - a.y) for a, b in pairwise(positions))
    changes = [math.dist(a, b) * FILM_FPS / 100 for a, b in pairwise(steps)]
    if not changes:
        return None
    peak = max(changes)
    return dict(frame=changes.index(peak) + 1, delta=round(peak, 2))


def measurements(clip, duration, contact):
    options = unreal.AnimPoseEvaluationOptions()
    options.incorporate_root_motion_into_pose = True

    def bone(t, name):
        pose = POSES.get_anim_pose_at_time(clip, t, options)
        return POSES.get_bone_pose(pose, name, unreal.AnimPoseSpaces.WORLD)

    def strings(t):
        at = unreal.MathLibrary.transform_location(bone(t, "weapon_r"), unreal.Vector(-25.7, .5, 42))
        return at.y, -at.x, at.z

    start, end = (bone(t, "root").translation for t in (0, duration))
    result = {"travel": [round(end.y - start.y, 1), round(start.x - end.x, 1)]}
    until = duration if contact is None else min(contact, duration)
    result["hipChange"] = peak_hip_change(lambda t: bone(t, "pelvis").translation, until)
    if contact is not None and .01 <= contact <= duration - .01:
        result["position"] = [round(v, 1) for v in strings(contact)]
        result["speed"] = round(math.dist(strings(contact - .01), strings(contact + .01)) / 2, 1)
    plants = {}
    for side in ("l", "r"):
        curve = "contact_" + side
        if LIB.does_curve_exist(clip, curve, unreal.RawCurveTrackTypes.RCT_FLOAT):
            times, values = LIB.get_float_keys(clip, curve)
            plants[side] = [round(t, 3) for i, (t, v) in enumerate(zip(times, values))
                            if v >= .99 and (i == 0 or values[i - 1] < .99)]
    if plants:
        result["plants"] = plants
    return result


def inspect(path):
    clip = unreal.load_asset(path)
    if not clip or not isinstance(clip, unreal.AnimSequence):
        raise ValueError(f"Cannot load {path} as an AnimSequence")
    tags = {str(k): v for k, v in unreal.EditorAssetLibrary.get_metadata_tag_values(clip).items()}
    markers = {str(m.get_editor_property("marker_name")): round(m.get_editor_property("time"), 5)
               for m in LIB.get_animation_sync_markers(clip)}
    sequence = tags.get("StrokeStudioSequence", "").partition(".")[0]
    duration = round(clip.get_play_length(), 5)
    skeleton = clip.get_editor_property("skeleton").get_path_name().partition(".")[0]
    name = path.split("/")[-1]
    wing = next((side for side in ("Forehand", "Backhand") if side in path.split("/") or name.startswith(side + "_")), "")
    labels = {key[6:]: value for key, value in tags.items() if key.startswith("Tennis")}
    if wing:
        labels.setdefault("Wing", wing)
        labels.setdefault("Family", "Groundstroke")
    match = re.fullmatch("A_4F4_(v[0-9]+(?:_[a-zA-Z]+)?)", name)
    if match:
        labels.setdefault("Version", match[1])
        labels.setdefault("Trial", "4F4")
    if name.startswith("A_4F4_"):
        labels.setdefault("Source", "3DTennisDS · 4F4")
    elif path.startswith("/Game/Generated/Takes/") or path == "/Game/Tennis/Strokes/" + wing:
        labels.setdefault("Source", "Kimodo")
    compatible = skeleton == "/Game/Characters/UEFN_Mannequin/Meshes/SK_UEFN_Mannequin"
    return dict(path=path, sequence=sequence, duration=duration, contact=markers.get("Contact"),
                skeleton=skeleton, compatible=compatible, labels=labels, credit=tags.get("Source", ""),
                metrics=measurements(clip, duration, markers.get("Contact")) if compatible else {})


def export():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.scan_paths_synchronous(list(ROOTS))
    paths = sorted(str(a.package_name) for root in ROOTS
                   for a in registry.get_assets_by_path(root, True, True) or []
                   if str(a.asset_class_path.asset_name) == "AnimSequence")
    old = json.loads(INDEX.read_text()) if INDEX.exists() else {}
    schema = hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
    cached = {row["path"]: row for row in old.get("assets", [])} if old.get("schema") == schema else {}
    rows = []
    for path in paths:
        package = GAME / "Content" / (path.removeprefix("/Game/") + ".uasset")
        stat = package.stat()
        stamp = f"{stat.st_mtime_ns}:{stat.st_size}"
        row = cached.get(path)
        if not row or row["stamp"] != stamp:
            row = inspect(path)
            row.update(stamp=stamp, revision=hashlib.sha256(package.read_bytes()).hexdigest()[:16])
        rows.append(row)
    INDEX.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile("w", dir=INDEX.parent, delete=False) as temp:
        json.dump(dict(schema=schema, updated=datetime.now(timezone.utc).isoformat(), assets=rows), temp, indent=2)
    Path(temp.name).replace(INDEX)
    return len(rows)


if __name__ == "__main__":
    print(f"Tennis Studio: indexed {export()} animations")
