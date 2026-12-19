"""Generates a swing with Kimodo in the open editor and saves the best take as a stroke clip.

Run it from the editor's Python tool, which `./launch.command editor` serves over MCP:

    import sys
    sys.path.insert(0, "<repo>/unreal-game/Scripts")
    import stroke
    await stroke.make("Forehand", "A tennis player hits a forehand ...")

It saves the take whose strings move fastest towards the net. Film it, and pass take= to save another one instead.
"""
import json

import animgenoffline_agent
import unreal

MESH = "/Game/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin"
KIMODO = "/Script/Kimodo.KimodoPoseGenerator"
# Racket::Strings in Source/Rally/Racket.cpp: the centre of the strings in the weapon_r bone's frame.
STRINGS = unreal.Vector(-25.7, 0.5, 42.0)
SIDE = {"Forehand": 1, "Backhand": -1}
RATE = 60


def contact(clip, side):
    """The strings' fastest moment towards the net at a hittable height: speed, seconds and [forward, right, up] in cm."""
    poses = unreal.AnimPoseExtensions
    options = unreal.AnimPoseEvaluationOptions()
    path = []
    for index in range(int(clip.get_play_length() * RATE) + 1):
        pose = poses.get_anim_pose_at_time(clip, index / RATE, options)
        hand = poses.get_bone_pose(pose, "weapon_r", unreal.AnimPoseSpaces.WORLD)
        at = unreal.MathLibrary.transform_location(hand, STRINGS)
        # Epic's mesh faces +Y.
        path.append((at.y, -at.x, at.z))
    best = (0.0, 0.0, [0, 0, 0])
    for index in range(1, len(path) - 1):
        forward, right, up = path[index]
        speed = (path[index + 1][0] - path[index - 1][0]) * RATE / 2
        if 60 <= up <= 130 and side * right >= 30 and speed > best[0]:
            best = (speed, index / RATE, [round(forward), round(right), round(up)])
    return best


async def make(wing, prompt, takes=4, seed=777, seconds=4.0, take=None):
    scripting = unreal.get_editor_subsystem(unreal.AnimGenOfflineScriptingSubsystem)
    sequence = scripting.open_or_create_level_sequence("/Game/Generated/LS_" + wing)
    sections = scripting.get_generated_animation_sections(sequence)
    if sections:
        section = sections[0]
    else:
        section = (await animgenoffline_agent.create_animation(
            "/Game/Generated/LS_" + wing, duration_seconds=seconds, skeletal_mesh=MESH,
            pose_generator_class_path=KIMODO, generate_animation=False))["section"]
    scripting.set_pose_generator_properties(section, json.dumps({"NumVariations": takes, "RandomSeed": seed}))
    scripting.set_anim_description(section, prompt)
    report = json.loads(await scripting.generate_animations_async([section], False, 100.0))
    entry = report["sections"][0]
    if entry["status"] not in ("generated", "up_to_date"):
        return {"status": entry["status"], "stage": entry["stage"], "error": entry["error"]}

    exported = json.loads(scripting.export_all_variations(section, "/Game/Generated/Takes/" + wing, True))["assets"]
    scored = []
    for variation in exported:
        speed, time, at = contact(unreal.load_asset(variation["asset"]), SIDE[wing])
        scored.append({"take": variation["variation_index"], "speed_cm_s": round(speed), "contact_s": round(time, 2), "strings": at})
    best = scored[take] if take is not None else max(scored, key=lambda candidate: candidate["speed_cm_s"])
    if not best["speed_cm_s"]:
        return {"status": "no take swings forward at a hittable height", "takes": scored}

    scripting.set_active_variation(section, best["take"])
    path = "/Game/Tennis/Strokes/" + wing
    scripting.export_animation(section, path, False)
    clip = unreal.load_asset(path)
    library = unreal.AnimationLibrary
    library.remove_animation_sync_markers_by_name(clip, "Contact")
    if "Stroke" not in [str(name) for name in library.get_animation_notify_track_names(clip)]:
        library.add_animation_notify_track(clip, "Stroke")
    library.add_animation_sync_marker(clip, "Contact", best["contact_s"], "Stroke")
    unreal.EditorAssetLibrary.set_metadata_tag(clip, "StrokeStudioSequence", sequence.get_path_name())
    unreal.EditorAssetLibrary.set_metadata_tag(clip, "TennisWing", wing)
    unreal.EditorAssetLibrary.set_metadata_tag(clip, "TennisSource", "Kimodo")
    unreal.EditorAssetLibrary.set_metadata_tag(clip, "TennisTake", str(best["take"]))
    unreal.EditorAssetLibrary.save_asset(path, False)
    import tennis_index
    tennis_index.export()
    return {"status": "saved " + path, "seconds": round(report["seconds"], 1), "best": best, "takes": scored}
